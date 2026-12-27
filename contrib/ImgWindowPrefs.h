// ============================================================================
// ImgWindow Contrib: Opt-In Atomic UI Preferences Store (ImgWindowPrefs.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Strictly opt-in, zero-dependency, header-only key=value preferences helper
// for X-Plane plugins that do not already have their own preferences file
// (unlike ImGui's imgui.ini, ImgWindow NEVER creates any file automatically).
//
// Turnkey 3-line usage:
//   ImgWindowPrefs prefs("Output/preferences/MyPlugin_ui.prf");
//   prefs.Bind("settings", *mSettingsWin); // loads now; auto-marks dirty on edits
//   prefs.Bind("toasts",   *mToastWin);
//   // Call prefs.SaveIfDirty() periodically or rely on ~ImgWindowPrefs() on stop.
//
// Works seamlessly with plain ImgWindow, ImgChromeWindow, ImgToastWindow,
// ImgTickerWindow, and ImgDocWindow (plus arbitrary raw key/value plugin strings
// via GetRaw() / SetRaw()). Writes atomically via temp file + rename so crashes
// never truncate prefs.
// ============================================================================

#pragma once

#ifndef IMGWINDOW_CONTRIB_IMGWINDOWPREFS_H
#define IMGWINDOW_CONTRIB_IMGWINDOWPREFS_H

#include "../ImgWindow.h"

#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class ImgWindowPrefs {
public:
    explicit ImgWindowPrefs(std::string filePath = std::string(), bool autoLoad = true)
        : mFilePath(std::move(filePath))
    {
        if (autoLoad && !mFilePath.empty()) {
            Load();
        }
    }

    ~ImgWindowPrefs() {
        if (mAutoSaveOnDestroy && !mFilePath.empty()) {
            SaveIfDirty();
        }
        if (mPrefsAlive) {
            *mPrefsAlive = false;
        }
    }

    ImgWindowPrefs(const ImgWindowPrefs&) = delete;
    ImgWindowPrefs& operator=(const ImgWindowPrefs&) = delete;

    void SetFilePath(std::string filePath) { mFilePath = std::move(filePath); }
    const std::string& GetFilePath() const { return mFilePath; }

    void SetAutoSaveOnDestroy(bool enable) { mAutoSaveOnDestroy = enable; }
    bool GetAutoSaveOnDestroy() const      { return mAutoSaveOnDestroy; }

    /** Loads key=value lines from mFilePath into memory (returns false if file
     *  does not exist yet or cannot be opened). */
    bool Load() {
        if (mFilePath.empty()) return false;
        std::ifstream in(mFilePath);
        if (!in.is_open()) return false;

        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.empty() || line[0] == '#') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos || eq == 0) continue;
            std::string key = line.substr(0, eq);
            std::string val = line.substr(eq + 1);
            mEntries[key] = std::move(val);
        }
        mDirty = false;
        return true;
    }

    /** Captures live state from all bound windows and writes the file atomically
     *  (write to `<path>.tmp`, flush, rename over `<path>`). */
    bool Save() {
        if (mFilePath.empty()) return false;
        for (const auto& b : mBindings) {
            if (b.alive && *b.alive && b.exportFn) {
                mEntries[b.key] = b.exportFn();
            }
        }

        const std::string tmpPath = mFilePath + ".tmp";
        {
            std::ofstream out(tmpPath, std::ios::out | std::ios::trunc);
            if (!out.is_open()) return false;
            out << "# ImgWindow UI Preferences (v1)\n";
            for (const auto& kv : mEntries) {
                out << kv.first << '=' << SanitizeSingleLine(kv.second) << '\n';
            }
            out.flush();
            if (!out.good()) return false;
        }

#if defined(_WIN32)
        // Windows std::rename fails if target exists; remove target first after tmp succeeded.
        std::remove(mFilePath.c_str());
#endif
        if (std::rename(tmpPath.c_str(), mFilePath.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            return false;
        }
        mDirty = false;
        return true;
    }

    /** Saves only if any bound window or raw key has been marked dirty. */
    bool SaveIfDirty() {
        for (const auto& b : mBindings) {
            if (b.alive && *b.alive && b.checkDirtyFn && b.checkDirtyFn()) {
                mDirty = true;
            }
        }
        if (!mDirty) return true;
        return Save();
    }

    void MarkDirty() { mDirty = true; }
    bool IsDirty() const { return mDirty; }

    /** Raw key/value access for custom plugin preferences stored in the same file. */
    bool HasKey(const std::string& key) const {
        return mEntries.find(key) != mEntries.end();
    }
    std::string GetRaw(const std::string& key, const std::string& defaultVal = std::string()) const {
        auto it = mEntries.find(key);
        return (it != mEntries.end()) ? it->second : defaultVal;
    }
    void SetRaw(const std::string& key, const std::string& value) {
        auto it = mEntries.find(key);
        if (it == mEntries.end() || it->second != value) {
            mEntries[key] = SanitizeSingleLine(value);
            mDirty = true;
        }
    }

    /** Binds any ImgWindow subclass (ImgChromeWindow, ImgToastWindow,
     *  ImgTickerWindow, ImgDocWindow, or plain ImgWindow): immediately imports
     *  any saved entry for `key`, and wires SetOnUserStateChangedCallback() so
     *  future edits automatically mark dirty.
     *
     *  For types exposing ExportStateString() / ImportStateString() (such as
     *  ImgChromeWindow, ImgToastWindow, ImgTickerWindow, and ImgDocWindow), those
     *  rich Layer-3 codecs are used; for plain ImgWindow subclasses,
     *  ExportWindowStateString() / ImportWindowStateString() is used automatically. */
    template <typename WinT>
    bool Bind(const std::string& key, WinT& win) {
        Unbind(key);

        bool loaded = false;
        auto it = mEntries.find(key);
        if (it != mEntries.end() && !it->second.empty()) {
            loaded = ImportDispatch(win, it->second.c_str(), 0);
        }

        std::shared_ptr<bool> aliveToken = win.GetAliveToken();

        Binding b;
        b.key   = key;
        b.alive = aliveToken;
        b.exportFn = [&win]() -> std::string {
            return ExportDispatch(win, 0);
        };
        b.checkDirtyFn = [&win]() -> bool {
            return win.ConsumeUserStateDirty();
        };
        mBindings.push_back(std::move(b));

        // Eagerly snapshot into mEntries on every dirty event so even if `win` is
        // destroyed before ~ImgWindowPrefs(), the latest edits are still flushed safely.
        // Also guards against ~ImgWindowPrefs() running before `win` is destroyed.
        std::shared_ptr<bool> prefsAlive = mPrefsAlive;
        const std::string keyCopy = key;
        win.SetOnUserStateChangedCallback([this, &win, aliveToken, prefsAlive, keyCopy]() {
            if (!prefsAlive || !*prefsAlive) return;
            if (aliveToken && *aliveToken) {
                mEntries[keyCopy] = ExportDispatch(win, 0);
            }
            mDirty = true;
        });
        return loaded;
    }

    /** Removes a previously bound window key (e.g. before destroying a window that
     *  has a shorter lifetime than this ImgWindowPrefs object). */
    void Unbind(const std::string& key) {
        for (size_t i = 0; i < mBindings.size(); ++i) {
            if (mBindings[i].key == key) {
                mBindings.erase(mBindings.begin() + static_cast<std::ptrdiff_t>(i));
                return;
            }
        }
    }

    void ClearBindings() { mBindings.clear(); }

private:
    // SFINAE dispatch: prefer rich Layer-3 ExportStateString / ImportStateString when present,
    // falling back seamlessly to Layer-1 ImgWindow::ExportWindowStateString / ImportWindowStateString.
    template <typename T>
    static auto ExportDispatch(const T& w, int) -> decltype(w.ExportStateString(), std::string()) {
        return w.ExportStateString();
    }
    template <typename T>
    static std::string ExportDispatch(const T& w, long) {
        return w.ExportWindowStateString();
    }

    template <typename T>
    static auto ImportDispatch(T& w, const char* s, int) -> decltype(w.ImportStateString(s), bool()) {
        return w.ImportStateString(s);
    }
    template <typename T>
    static bool ImportDispatch(T& w, const char* s, long) {
        return w.ImportWindowStateString(s);
    }

    static std::string SanitizeSingleLine(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) {
            if (c != '\r' && c != '\n') out.push_back(c);
        }
        return out;
    }

    struct Binding {
        std::string                  key;
        std::shared_ptr<bool>        alive;
        std::function<std::string()> exportFn;
        std::function<bool()>        checkDirtyFn;
    };

    std::string                        mFilePath;
    std::map<std::string, std::string> mEntries;
    std::vector<Binding>               mBindings;
    bool                               mDirty             = false;
    bool                               mAutoSaveOnDestroy = true;
    std::shared_ptr<bool>              mPrefsAlive        = std::make_shared<bool>(true);
};

#endif // IMGWINDOW_CONTRIB_IMGWINDOWPREFS_H
