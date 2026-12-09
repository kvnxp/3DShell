#ifndef _3D_SHELL_APPS_H
#define _3D_SHELL_APPS_H

#include <3ds.h>
#include <codecvt>
#include <locale>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "panel_app.h"
#include "screen.h"
#include "textures.h"
#include "fs.h"

#include "file_explorer_screen.h"
#include "notepad_screen.h"
#include "net_loader_panel.h"
#include "settings_panel.h"

/* System application registry: the app drawer is built from this list.
 * Adding an application to the system = one entry here. */
namespace Apps {

    enum Id {
        AppExplorer,
        AppNotepad,
        AppNetLoader,
        AppSettings,
        AppHomebrew
    };

    struct Entry {
        std::string name;
        C2D_Image icon;
        Id id;
        /* Exactly one of these: fullscreen screen app vs bottom-panel app. */
        std::function<std::unique_ptr<UI::Screen>()> create_screen;
        std::function<std::unique_ptr<GUI::PanelApp>()> create_panel;
        /* When set, the entry is a homebrew payload launched via HBLoader
         * instead of creating a screen/panel. */
        std::string launch_path;

        bool is_fullscreen() const { return (bool)create_screen; }
        bool launches_hb() const { return !launch_path.empty(); }
    };

    inline const std::vector<Entry> &List(void) {
        static const std::vector<Entry> list = {
            { "File Explorer", icon_dir, AppExplorer,
              []() -> std::unique_ptr<UI::Screen> {
                  auto screen = std::make_unique<GUI::FileExplorerScreen>();
                  if (R_FAILED(screen->Init()))
                      return nullptr;
                  return screen;
              },
              nullptr },
            { "Notepad", icon_notepad, AppNotepad,
              []() -> std::unique_ptr<UI::Screen> {
                  return std::make_unique<GUI::NotepadScreen>();
              },
              nullptr },
            { "NetLoader", icon_ftp, AppNetLoader, nullptr,
              []() -> std::unique_ptr<GUI::PanelApp> {
                  return std::make_unique<GUI::NetLoaderPanel>();
              } },
            { "Settings", icon_settings, AppSettings, nullptr,
              []() -> std::unique_ptr<GUI::PanelApp> {
                  return std::make_unique<GUI::SettingsPanel>();
              } }
        };
        return list;
    }

    inline const std::vector<Entry> &Homebrew(void) {
        static std::vector<Entry> list;
        list.clear();

        std::vector<FS_DirectoryEntry> fs_entries;
        if (R_SUCCEEDED(FS::GetDirList("/3ds", fs_entries, FileType3dsx))) {
            for (const auto &e : fs_entries) {
                if (e.attributes & FS_ATTRIBUTE_DIRECTORY)
                    continue;

                std::u16string clean;
                for (size_t i = 0; e.name[i]; i++) {
                    u16 ch = e.name[i];
                    if ((ch < 0xD800) || (ch > 0xDFFF))
                        clean.push_back((char16_t)ch);
                }
                std::string name = std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}.to_bytes(clean);
                if (name.empty())
                    continue;

                list.push_back(Entry{ name, icon_dir, AppHomebrew, nullptr, nullptr,
                                      ("sdmc:/3ds/" + name) });
            }
        }

        return list;
    }
}

#endif
