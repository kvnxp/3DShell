#include "actions_panel.h"

#include <codecvt>
#include <locale>

#include "file_explorer_screen.h"
#include "delete_screen.h"
#include "properties_screen.h"
#include "osk.h"

#include <c2d_helper.h>
#include <colours.h>
#include <config.h>
#include <fs.h>
#include <screen_manager.h>
#include <textures.h>
#include <touch.h>
#include <utils.h>

#include "gui.h"

namespace GUI {

/* Clipboard state: survives panel closes (copy/move two-step flow). */
static bool copy = false;
static bool move = false;

ActionsPanel::ActionsPanel(FileExplorerScreen *owner, MenuItem *item) 
    : owner_(owner), item_(item) {}

void ActionsPanel::OnFrame(u64 delta_time) {
    (void)delta_time;
}

void ActionsPanel::Draw() {
    C2D::Rect(0, 20, 400, 35, cfg.dark_theme? MENU_BAR_DARK : STATUS_BAR_LIGHT); // Menu bar
    C2D::Rect(0, 55, 320, 185, cfg.dark_theme? BLACK_BG : WHITE);

    C2D::Text(10, 30, 0.44f, WHITE, "Actions");

    // Grid layout: 3 columns x 3 rows
    const int grid_x = 20;
    const int grid_y = 60;
    const int cell_w = 90;
    const int cell_h = 40;
    const int gap_x = 10;
    const int gap_y = 5;
    
    int row = 0;
    int col = 0;
    
    // Draw grid cells
    for (int i = 0; i < COUNT; i++) {
        int x = grid_x + col * (cell_w + gap_x);
        int y = grid_y + row * (cell_h + gap_y);
        
        // Selection highlight
        if (i == selection_) {
            C2D::Rect(x - 2, y - 2, cell_w + 4, cell_h + 4, 
                      cfg.dark_theme? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
        }
        
        // Cell background
        C2D::Rect(x, y, cell_w, cell_h, 
                  cfg.dark_theme? MENU_BAR_DARK : MENU_BAR_LIGHT);
        
        // Cell text
        const char* label = nullptr;
        switch (i) {
            case NEW_FILE: label = "New File"; break;
            case NEW_FOLDER: label = "New Folder"; break;
            case PROPERTIES: label = "Properties"; break;
            case RENAME: label = "Rename"; break;
            case COPY: label = copy ? "Paste" : "Copy"; break;
            case CANCEL: label = "Cancel"; break;
            case MOVE: label = move ? "Paste" : "Move"; break;
            case DELETE_ACTION: label = "Delete"; break;
            case REFRESH: label = "Refresh"; break;
        }
        
        if (label) {
            float text_width = 0.0f;
            C2D::GetTextSize(0.40f, &text_width, nullptr, label);
            C2D::Text(x + (cell_w - text_width) / 2, y + 15, 0.40f, 
                      cfg.dark_theme? WHITE : BLACK, label);
        }
        
        col++;
        if (col >= 3) {
            col = 0;
            row++;
        }
    }
}

void ActionsPanel::OnKeyHeld(u32 k_held) {
    (void)k_held;
    Touch::Update();
}

void ActionsPanel::OnKeyDown(u32 k_down) {
    // Navigation
    int row = selection_ / 3;
    int col = selection_ % 3;
    
        if (k_down & KEY_UP) {
            if (row > 0) selection_ -= 3;
        } else if (k_down & KEY_DOWN) {
            if (row < 2 && selection_ + 3 < COUNT) selection_ += 3;
        } else if (k_down & KEY_LEFT) {
            if (col > 0) selection_--;
        } else if (k_down & KEY_RIGHT) {
            if (col < 2 && selection_ + 1 < COUNT) selection_++;
        }

        if (k_down & KEY_A)
            PerformAction(static_cast<Action>(selection_));
        else if ((k_down & KEY_B) || (k_down & KEY_X))
            Close();
}

void ActionsPanel::OnTouch(const touchPosition &touch, bool down) {
    if (!down)
        return;

    // Grid layout: 3 columns x 3 rows
    const int grid_x = 20;
    const int grid_y = 60;
    const int cell_w = 90;
    const int cell_h = 40;
    const int gap_x = 10;
    const int gap_y = 5;
    
    for (int i = 0; i < COUNT; i++) {
        int row = i / 3;
        int col = i % 3;
        int x = grid_x + col * (cell_w + gap_x);
        int y = grid_y + row * (cell_h + gap_y);
        
        if (Touch::Rect(x, y, x + cell_w, y + cell_h)) {
            selection_ = i;
            PerformAction(static_cast<Action>(i));
            return;
        }
    }
}

void ActionsPanel::PerformAction(Action action) {
    switch (action) {
        case NEW_FILE: {
            std::string path = cfg.cwd;
            std::string name = OSK::GetText("New File", "Enter file name");
            if (!name.empty()) {
                path.append(name);
                std::u16string path_u16 = std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}.from_bytes(path.data());

                if (R_SUCCEEDED(FSUSER_CreateFile(archive, fsMakePath(PATH_UTF16, path_u16.c_str()), 0, 0))) {
                    if (ListingChanged)
                        ListingChanged();
                }
            }
            break;
        }

        case NEW_FOLDER: {
            std::string path = cfg.cwd;
            std::string name = OSK::GetText("New Folder", "Enter folder name");
            if (!name.empty()) {
                path.append(name);
                std::u16string path_u16 = std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}.from_bytes(path.data());

                if (R_SUCCEEDED(FSUSER_CreateDirectory(archive, fsMakePath(PATH_UTF16, path_u16.c_str()), 0))) {
                    if (ListingChanged)
                        ListingChanged();
                }
            }
            break;
        }

        case PROPERTIES: {
            owner_->OpenDialog(std::make_unique<PropertiesScreen>(owner_, item_));
            break;
        }

        case RENAME: {
            if (item_->entries.empty() || (item_->selected >= static_cast<int>(item_->entries.size())))
                break;

            std::string new_name = OSK::GetText(owner_->EntryNameUtf8(), "Enter new name");
            if (!new_name.empty()) {
                if (R_SUCCEEDED(FS::Rename(&item_->entries[item_->selected], new_name.c_str()))) {
                    if (ListingChanged)
                        ListingChanged();
                }
            }
            break;
        }

        case COPY: {
            if (!copy) {
                // First press: stage the selection; paste happens elsewhere.
                move = false;
                if (item_->checked_count <= 1) {
                    if (!item_->entries.empty() && (item_->selected < static_cast<int>(item_->entries.size())))
                        FS::Copy(&item_->entries[item_->selected], cfg.cwd);
                }
                copy = true;
            } else {
                // Second press: paste the staged entries here.
                if ((item_->checked_count > 1) && (item_->checked_cwd.compare(cfg.cwd) != 0)) {
                    Result ret = 0;
                    std::vector<FS_DirectoryEntry> entries;
                    if (R_FAILED(ret = FS::GetDirList(item_->checked_cwd.data(), entries)))
                        return;
                    for (u32 i = 0; i < item_->checked_copy.size(); i++) {
                        if (i >= entries.size())
                            break;
                        if (item_->checked_copy.at(i)) {
                            FS::Copy(&entries[i], item_->checked_cwd);
                            if (R_FAILED(FS::Paste())) {
                                FS::GetDirList(cfg.cwd, item_->entries);
                                ResetCheckbox(item_);
                                break;
                            }
                        }
                    }
                    FS::GetDirList(cfg.cwd, item_->entries);
                    ResetCheckbox(item_);
                } else {
                    if (R_SUCCEEDED(FS::Paste())) {
                        FS::GetDirList(cfg.cwd, item_->entries);
                        ResetCheckbox(item_);
                    }
                }
                copy = false;
                if (ListingChanged)
                    ListingChanged();
            }
            break;
        }

        case CANCEL: {
            // Drop any staged copy/move.
            copy = false;
            move = false;
            break;
        }

        case MOVE: {
            if (!move) {
                // First press: stage the selection; the move completes elsewhere.
                copy = false;
                if (item_->checked_count <= 1) {
                    if (!item_->entries.empty() && (item_->selected < static_cast<int>(item_->entries.size())))
                        FS::Copy(&item_->entries[item_->selected], cfg.cwd);
                }
                move = true;
            } else {
                // Second press: move the staged entries here.
                if ((item_->checked_count > 1) && (item_->checked_cwd.compare(cfg.cwd) != 0)) {
                    Result ret = 0;
                    std::vector<FS_DirectoryEntry> entries;
                    if (R_FAILED(ret = FS::GetDirList(item_->checked_cwd.data(), entries)))
                        return;
                    for (u32 i = 0; i < item_->checked_copy.size(); i++) {
                        if (i >= entries.size())
                            break;
                        if (item_->checked_copy.at(i)) {
                            FS::Copy(&entries[i], item_->checked_cwd);
                            if (R_FAILED(FS::Move())) {
                                FS::GetDirList(cfg.cwd, item_->entries);
                                ResetCheckbox(item_);
                                break;
                            }
                        }
                    }
                    FS::GetDirList(cfg.cwd, item_->entries);
                    ResetCheckbox(item_);
                } else if (R_SUCCEEDED(FS::Move())) {
                    FS::GetDirList(cfg.cwd, item_->entries);
                    ResetCheckbox(item_);
                }
                move = false;
                if (ListingChanged)
                    ListingChanged();
            }
            break;
        }

        case DELETE_ACTION: {
            owner_->OpenDialog(std::make_unique<DeleteScreen>(owner_, item_));
            break;
        }

        case REFRESH: {
            if (ListingChanged)
                ListingChanged();
            break;
        }

        default:
            break;
    }
}

}
