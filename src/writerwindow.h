// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The image writer window: pick an image, pick a removable device, write it
// with a live progress bar. Writing is destructive and needs an explicit
// confirmation with the target named, per the personal-file safety rules.

#pragma once

#include "devicewriter.h"

#include "base/signal.h"
#include "ui/geometry.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace Lingmo::ui {
class Window;
class View;
class Label;
class Button;
class HeaderButton;
class Menu;
class ComboBox;
class CheckBox;
class ProgressBar;
class WindowHeader;
class AboutDialog;
class ConfirmDialog;
}

namespace Lingmo::Files {
class VolumeManager;
}

namespace writer {

class WriterWindow
{
public:
    explicit WriterWindow(std::string image = {});
    ~WriterWindow();

    WriterWindow(const WriterWindow&) = delete;
    WriterWindow& operator=(const WriterWindow&) = delete;

    void show();
    void showAbout();
    void layoutContent(const Lingmo::ui::RectF& area);

    Lingmo::ui::Window& window() const { return *m_window; }

private:
    void chooseImage();
    void refreshDevices();
    void startWrite();
    void beginWrite(std::string image, std::string device);
    void showMenu();

    std::string m_image;
    std::vector<Device> m_devices;

    std::unique_ptr<Lingmo::Files::VolumeManager> m_volumes;

    std::unique_ptr<Lingmo::ui::Window> m_window;
    Lingmo::ui::View* m_root = nullptr;
    Lingmo::ui::WindowHeader* m_header = nullptr;
    Lingmo::ui::HeaderButton* m_menuButton = nullptr;
    Lingmo::ui::View* m_content = nullptr;
    Lingmo::ui::Label* m_title = nullptr;
    Lingmo::ui::Label* m_imageLabel = nullptr;
    Lingmo::ui::Button* m_imageButton = nullptr;
    Lingmo::ui::Label* m_deviceLabel = nullptr;
    Lingmo::ui::ComboBox* m_deviceBox = nullptr;
    Lingmo::ui::Button* m_refreshButton = nullptr;
    Lingmo::ui::Button* m_writeButton = nullptr;
    Lingmo::ui::CheckBox* m_verify = nullptr;
    Lingmo::ui::ProgressBar* m_progress = nullptr;
    Lingmo::ui::Label* m_status = nullptr;
    std::atomic_bool m_cancelled{false};
    std::unique_ptr<Lingmo::ui::Menu> m_localMenu;
    std::unique_ptr<Lingmo::ui::AboutDialog> m_about;
    std::unique_ptr<Lingmo::ui::ConfirmDialog> m_confirm;
    std::unique_ptr<class GlobalMenu> m_menu;
    Lingmo::base::Subscription m_menuSubscription;
};

} // namespace writer
