#ifndef _3D_SHELL_APP_DRAWER_PANEL_H
#define _3D_SHELL_APP_DRAWER_PANEL_H

#include <codecvt>
#include <functional>
#include <locale>
#include <string>
#include <vector>

#include <panel_app.h>
#include <textures.h>
#include <c2d_helper.h>
#include <colours.h>
#include <config.h>
#include <utils.h>

#include "apps.h"
#include "hbloader.h"
#include "icon_cache.h"

namespace GUI {

/* GNOME-style app drawer (list mode): tabs between the system app list
 * ("Apps") and the homebrew payload list ("3dsx"). Fullscreen apps are
 * handed to LaunchScreen; panel apps to SwitchPanel (both wired by the
 * desktop); homebrew payloads go through HBLoader. */
class AppDrawerPanel : public GUI::PanelApp {
public:
    std::function<void(std::unique_ptr<UI::Screen>)> LaunchScreen;
    std::function<void(Apps::Id, std::unique_ptr<GUI::PanelApp>)> SwitchPanel;

    void Draw() override {
        C2D::Rect(bounds_.x, bounds_.y, bounds_.w, bounds_.h, cfg.dark_theme? BLACK_BG : WHITE);

        C2D::Textf(10, bounds_.y + 10, 0.6f, (tab_ == 0)? (cfg.dark_theme? WHITE : BLACK) : C2D_Color32(150, 150, 150, 255), "Apps");
        C2D::Textf(110, bounds_.y + 10, 0.6f, (tab_ == 1)? (cfg.dark_theme? WHITE : BLACK) : C2D_Color32(150, 150, 150, 255), "3dsx");

        const std::vector<Apps::Entry> &apps = CurrentList();
        /* Reserve space for pagination dots at the bottom */
        const int visible = (bounds_.h > 52.0f)? static_cast<int>((bounds_.h - 52.0f) / ROW_HEIGHT) : 1;
        float y = bounds_.y + 40;

        for (int i = start_; i < static_cast<int>(apps.size()); i++) {
            if (i >= (start_ + visible))
                break;

            const Apps::Entry &entry = apps[i];

            if (selection_ == i)
                C2D::Rect(bounds_.x, y, bounds_.w, ROW_HEIGHT, cfg.dark_theme? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);

            std::string label = entry.name;
            bool drew_icon = false;
            if (entry.launches_hb()) {
                C2D_Image icon;
                std::string name;
                
                /* Try to load from cache first */
                if (IconCache::LoadFromCache(entry.launch_path, &icon, &name)) {
                    C2D::ImageScale(icon, 20, y + 10, 16.0f / 48.0f, 16.0f / 48.0f);
                    drew_icon = true;
                    if (!name.empty())
                        label = name;
                }
            }
            if (!drew_icon)
                C2D::Image(entry.icon, 20, y + 10);

            C2D::Text(60, y + 12, 0.5f, cfg.dark_theme? WHITE : BLACK, label);
            y += ROW_HEIGHT;
        }

        /* Pagination dots at the bottom */
        const int total_pages = (static_cast<int>(apps.size()) + visible - 1) / visible;
        if (total_pages > 1) {
            const int current_page = (start_ / visible) + 1;
            const float dot_y = bounds_.y + bounds_.h - 12.0f;
            const float dot_spacing = 12.0f;
            const float dots_start = (bounds_.w - (total_pages * dot_spacing)) / 2.0f;
            
            for (int i = 0; i < total_pages; i++) {
                const float dot_x = dots_start + (i * dot_spacing);
                const bool active = (i + 1 == current_page);
                
                if (active) {
                    C2D::Rect(dot_x, dot_y, 8.0f, 8.0f, cfg.dark_theme? WHITE : BLACK);
                } else {
                    C2D::Rect(dot_x, dot_y, 8.0f, 8.0f, cfg.dark_theme? C2D_Color32(100, 100, 100, 255) : C2D_Color32(180, 180, 180, 255));
                }
            }
        }
    }

    void OnFrame(u64 delta_time) override {
        (void)delta_time;

        const std::vector<Apps::Entry> &apps = CurrentList();
        const int visible = (bounds_.h > 52.0f)? static_cast<int>((bounds_.h - 52.0f) / ROW_HEIGHT) : 1;
        
        /* Ensure icon cache is initialized */
        static bool cache_initialized = false;
        if (!cache_initialized) {
            IconCache::Init();
            cache_initialized = true;
        }
        
        /* Check if any icons need to be extracted */
        bool needs_update = false;
        for (int i = start_; i < static_cast<int>(apps.size()); i++) {
            if (i >= (start_ + visible))
                break;
            if (!apps[i].launches_hb())
                continue;
            
            /* Check if this icon is cached */
            C2D_Image icon;
            std::string name;
            if (!IconCache::LoadFromCache(apps[i].launch_path, &icon, &name)) {
                needs_update = true;
                break;
            }
        }
        
        /* If any icons need to be extracted, do it now */
        if (needs_update) {
            for (int i = start_; i < static_cast<int>(apps.size()); i++) {
                if (i >= (start_ + visible))
                    break;
                if (!apps[i].launches_hb())
                    continue;
                
                /* Try to load from cache first */
                C2D_Image icon;
                std::string name;
                
                if (!IconCache::LoadFromCache(apps[i].launch_path, &icon, &name)) {
                    /* Not in cache, extract it */
                    if (IconCache::LoadFrom3DSX(apps[i].launch_path, &icon, &name)) {
                        /* Save to cache */
                        IconCache::SaveToCache(apps[i].launch_path, icon, name);
                    }
                }
            }
        }
    }

    void OnKeyDown(u32 k_down) override {
        if (k_down & KEY_CPAD_LEFT) {
            tab_ = (tab_ + 1) % 2;
            selection_ = 0;
            start_ = 0;
            return;
        }
        else if (k_down & KEY_CPAD_RIGHT) {
            tab_ = (tab_ + 1) % 2;
            selection_ = 0;
            start_ = 0;
            return;
        }

        const std::vector<Apps::Entry> &apps = CurrentList();
        const int count = static_cast<int>(apps.size());

        if (count > 0) {
            const int visible = (bounds_.h > 52.0f)? static_cast<int>((bounds_.h - 52.0f) / ROW_HEIGHT) : 1;
            
            if (k_down & KEY_DUP)
                selection_--;
            else if (k_down & KEY_DDOWN)
                selection_++;
            
            Utils::SetBounds(&selection_, 0, count - 1);

            /* Keep selection visible */
            if (selection_ < start_)
                start_ = selection_;
            if (selection_ >= (start_ + visible))
                start_ = selection_ - visible + 1;

            const int page = visible;

            if (k_down & KEY_DLEFT) {
                selection_ = (selection_ - page) < 0 ? 0 : (selection_ - page);
                if (selection_ < start_)
                    start_ = selection_;
            }
            else if (k_down & KEY_DRIGHT) {
                selection_ += page;
                if (selection_ >= count)
                    selection_ = count - 1;
                if (selection_ > (start_ + page - 1))
                    start_ = selection_ - (page - 1);
            }
        }

        if (k_down & KEY_A)
            Launch();
        else if (k_down & KEY_B)
            Close();
    }

    void OnTouch(const touchPosition &touch, bool down) override {
        if (!down) {
            touching_ = false;
            return;
        }

        if (touching_)
            return;

        touching_ = true;

        if (touch.py < (bounds_.y + 40)) {
            if (touch.px < 50)
                tab_ = (tab_ == 0)? 1 : 0;
            else if (touch.px < 170)
                tab_ = (tab_ == 1)? 0 : 1;
            selection_ = 0;
            start_ = 0;
            return;
        }

        const int visible = (bounds_.h > 52.0f)? static_cast<int>((bounds_.h - 52.0f) / ROW_HEIGHT) : 1;
        int row = static_cast<int>((touch.py - (bounds_.y + 40)) / ROW_HEIGHT);
        if ((row >= 0) && (row < visible)) {
            selection_ = start_ + row;
            Launch();
        }
    }

private:
    const std::vector<Apps::Entry> &CurrentList() const {
        return (tab_ == 1)? Apps::Homebrew() : Apps::List();
    }

    static std::u16string ToU16(const std::string &s) {
        return std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}.from_bytes(s);
    }

    void Launch() {
        const std::vector<Apps::Entry> &apps = CurrentList();
        if (apps.empty())
            return;

        if (selection_ < 0)
            return;
        if (selection_ >= static_cast<int>(apps.size()))
            return;

        const Apps::Entry &entry = apps[selection_];

        if (entry.launches_hb()) {
            if (HBLoader::Boot(entry.launch_path))
                Close();
            return;
        }

        if (entry.is_fullscreen()) {
            if (LaunchScreen)
                LaunchScreen(entry.create_screen());
        }
        else if (SwitchPanel) {
            SwitchPanel(entry.id, entry.create_panel());
        }
    }

    int selection_ = 0;
    int start_ = 0;
    int tab_ = 0;
    bool touching_ = false;
    static constexpr float ROW_HEIGHT = 40.0f;
};

}

#endif
