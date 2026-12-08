// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "writerwindow.h"

#include "globalmenu.h"
#include "lingmo/files/volume_manager.h"

#include "base/event_loop.h"
#include "base/i18n.h"
#include "base/thread_pool.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/check_box.h"
#include "ui/color_provider.h"
#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/file_chooser.h"
#include "ui/header_button.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/progress_bar.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

using Lingmo::I18n::tr;

namespace writer {

namespace {

constexpr double kHeaderHeight = 46;
constexpr double kSideMargin = 32;
constexpr double kRowSpacing = 16;

std::string formatSize(uint64_t bytes)
{
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = double(bytes);
    int unit = 0;
    while (value >= 1000 && unit < 4) {
        value /= 1000;
        ++unit;
    }
    char buffer[32];
    if (unit == 0)
        std::snprintf(buffer, sizeof(buffer), "%llu B", (unsigned long long)bytes);
    else
        std::snprintf(buffer, sizeof(buffer), "%.1f %s", value, units[unit]);
    return buffer;
}

class HeaderContent : public Lingmo::ui::View
{
public:
    HeaderContent()
    {
        title = addChild<Lingmo::ui::Label>();
        title->setVerticallyCentered(true);
        title->setFontSize(15);
        title->setWeight(600);
        title->setColor(Lingmo::ui::ColorId::Text);
        menu = addChild<Lingmo::ui::HeaderButton>("menu", 32);
        menu->setName("menu-button");
    }

    Lingmo::ui::Label* title;
    Lingmo::ui::HeaderButton* menu;

protected:
    void layout() override
    {
        const double height = geometry().height;
        double right = geometry().width - 8;
        if (menu->isVisible()) {
            menu->setGeometry({right - 32, centered(height, 32), 32, 32});
            right -= 32 + 6;
        }
        // Top-bottom layout: the title is centred in the header band.
        const Lingmo::ui::SizeF hint = title->sizeHint();
        const double x = centered(geometry().width, hint.width);
        title->setGeometry({x, centered(height, hint.height), hint.width, hint.height});
    }

private:
    static double centered(double outer, double inner) { return std::max(0.0, (outer - inner) / 2); }
};

class WriterRoot : public Lingmo::ui::View
{
public:
    WriterRoot(WriterWindow& owner, Lingmo::ui::WindowHeader* header)
        : m_owner(owner)
        , m_header(header)
    {
        setName("writer-root");
    }

protected:
    void layout() override
    {
        const Lingmo::ui::RectF rect = localRect();
        m_header->setGeometry({0, 0, rect.width, kHeaderHeight});
        if (Lingmo::ui::Window* surface = window())
            surface->setBackgroundBlur(rect, Lingmo::ui::Theme::current().windowRadius);
        m_owner.layoutContent({0, kHeaderHeight, rect.width, std::max(0.0, rect.height - kHeaderHeight)});
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        const Lingmo::ui::RectF rect = localRect();
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        // Top-bottom layout: the header band is the upper glass region. Where
        // the compositor draws no glass it falls back to the themed surface,
        // matching Calculator, so the header never reads as a blank strip.
        const bool glass = window() && window()->backgroundGlassAvailable();
        if (!glass)
            painter.fillRect({0, 0, rect.width, kHeaderHeight}, theme.secondBackground);
        painter.fillRect({0, kHeaderHeight, rect.width, std::max(0.0, rect.height - kHeaderHeight)},
                         theme.background);
    }

private:
    WriterWindow& m_owner;
    Lingmo::ui::WindowHeader* m_header;
};

} // namespace

WriterWindow::WriterWindow(std::string image)
    : m_image(std::move(image))
    , m_volumes(std::make_unique<Lingmo::Files::VolumeManager>())
    , m_window(std::make_unique<Lingmo::ui::Window>())
{
    m_window->setTitle(tr("Image Writer"));
    m_window->setRestoresSize("imageWriter");
    m_window->setMinimumSize({560, 460});
    m_window->resize({640, 520});

    m_about = std::make_unique<Lingmo::ui::AboutDialog>(m_window.get());
    m_about->setName(tr("Image Writer"));
    m_about->setIconSource("lingmo-image-writer");
    m_about->setDescription(tr("Write an image to a removable device."));

    m_menu = std::make_unique<GlobalMenu>(Lingmo::ui::Application::instance()->sessionBus(), [this](int32_t id) {
        if (id == 4) {
            showAbout();
        } else if (id == 2) {
            Lingmo::ui::Application::instance()->quit();
        }
    });

    auto header = std::make_unique<Lingmo::ui::WindowHeader>(kHeaderHeight);
    header->setMinimizeVisible(true);
    header->setMaximizeVisible(true);
    header->setCloseVisible(true);
    header->setButtonMargin(4);
    header->setButtonsCentered(true);
    m_header = header.get();
    auto headerContent = std::make_unique<HeaderContent>();
    m_title = headerContent->title;
    m_title->setText(tr("Image Writer"));
    m_menuButton = headerContent->menu;
    m_menuButton->onClicked = [this] { showMenu(); };
    header->setContentView(std::move(headerContent));

    auto root = std::make_unique<WriterRoot>(*this, m_header);
    m_root = root.get();
    root->addChild(std::move(header));

    m_content = root->addChild<Lingmo::ui::View>();
    m_content->setName("writer-content");

    m_imageLabel = m_content->addChild<Lingmo::ui::Label>();
    m_imageLabel->setFontSize(14);
    m_imageLabel->setColor(Lingmo::ui::ColorId::Text);
    m_imageLabel->setWrap(true);
    m_imageButton = m_content->addChild<Lingmo::ui::Button>(tr("Choose Image…"));
    m_imageButton->setName("choose-image");
    m_imageButton->onClicked = [this] { chooseImage(); };

    m_deviceLabel = m_content->addChild<Lingmo::ui::Label>(tr("Target device"));
    m_deviceLabel->setFontSize(14);
    m_deviceLabel->setColor(Lingmo::ui::ColorId::Text);
    m_deviceBox = m_content->addChild<Lingmo::ui::ComboBox>();
    m_deviceBox->setName("device-box");
    m_refreshButton = m_content->addChild<Lingmo::ui::Button>(tr("Refresh"));
    m_refreshButton->setName("refresh-devices");
    m_refreshButton->onClicked = [this] { refreshDevices(); };

    m_writeButton = m_content->addChild<Lingmo::ui::Button>(tr("Write"));
    m_writeButton->setName("write-button");
    m_writeButton->setEnabled(false);
    m_writeButton->onClicked = [this] { startWrite(); };

    m_verify = m_content->addChild<Lingmo::ui::CheckBox>(tr("Verify the written data"));
    m_verify->setName("verify-write");
    m_verify->setChecked(true);

    m_progress = m_content->addChild<Lingmo::ui::ProgressBar>();
    m_progress->setName("write-progress");
    m_progress->setVisible(false);
    m_status = m_content->addChild<Lingmo::ui::Label>();
    m_status->setFontSize(13);
    m_status->setWrap(true);
    m_status->setColor(Lingmo::ui::ColorId::DisabledText);
    m_status->setVisible(false);

    m_window->setContentView(std::move(root));

    const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
    const bool glass = m_window->backgroundGlassAvailable();
    m_window->setBackgroundColor(glass ? Lingmo::ui::Color{0, 0, 0, 0} : theme.background);
    if (glass) {
        m_window->setBackgroundGlass(Lingmo::ui::popupGlass(theme.darkMode));
        m_window->setBackgroundBlur({0, 0, 640, 520}, theme.windowRadius);
    } else {
        m_window->setBackgroundGlass(std::nullopt);
        m_window->setBackgroundBlur({}, 0);
    }

    m_window->onCloseRequested = [this] {
        Lingmo::base::EventLoop::current()->post([this] { Lingmo::ui::Application::instance()->quit(); });
    };

    m_menuSubscription = m_menu->availabilityChanged.connect([this](bool available) {
        m_menuButton->setVisible(!available);
        m_header->requestLayout();
    });
    m_menuButton->setVisible(!m_menu->available());

    if (!m_image.empty())
        m_imageLabel->setText(m_image);
    refreshDevices();
}

WriterWindow::~WriterWindow() = default;

void WriterWindow::show()
{
    m_window->show();
}

void WriterWindow::showAbout()
{
    m_about->show();
}

void WriterWindow::chooseImage()
{
    auto chooser = std::make_unique<Lingmo::ui::FileChooser>(m_window.get());
    chooser->setMode(Lingmo::ui::FileChooser::Mode::OpenFile);
    chooser->setTitle(tr("Choose an image"));
    chooser->setFilters({Lingmo::ui::FileChooser::Filter::fromNameFilter("Disk images (*.iso *.img)")});
    chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
        if (!paths.empty()) {
            m_image = paths.front();
            m_imageLabel->setText(m_image);
            refreshDevices();
        }
    };
    chooser->open();
}

void WriterWindow::refreshDevices()
{
    m_devices = listDevices(*m_volumes);
    std::vector<std::string> items;
    for (const Device& device : m_devices)
        items.push_back(device.device + " — " + device.name + " (" + formatSize(device.size) + ")");
    m_deviceBox->setItems(items);
    if (!items.empty())
        m_deviceBox->setCurrentIndex(0);
    m_writeButton->setEnabled(!m_image.empty() && !m_devices.empty());
}

void WriterWindow::startWrite()
{
    const int index = m_deviceBox->currentIndex();
    if (m_image.empty() || index < 0 || index >= int(m_devices.size()))
        return;

    const Device target = m_devices[size_t(index)];
    if (!m_confirm)
        m_confirm = std::make_unique<Lingmo::ui::ConfirmDialog>(m_window.get(), tr("Write image"));
    m_confirm->setText(tr("This writes ") + m_image + tr(" to ") + target.device +
                       tr(" and erases the whole device."));
    m_confirm->setConfirmText(tr("Write"));
    m_confirm->setDestructive(true);
    const std::string image = m_image;
    const std::string device = target.device;
    m_confirm->onAccepted = [this, image, device] { beginWrite(image, device); };
    m_confirm->show();
}

void WriterWindow::beginWrite(std::string image, std::string device)
{
    m_status->setVisible(true);
    m_status->setText(tr("Writing ") + image + tr(" to ") + device + tr(" — this erases the whole device."));
    m_status->setColor(Lingmo::ui::ColorId::DestructiveAction);

    m_cancelled.store(false);
    m_progress->setVisible(true);
    m_progress->setValue(0);
    m_writeButton->setEnabled(false);

    const bool verify = m_verify->isChecked();
    Lingmo::base::ThreadPool::global().run(
        [this, image, device, verify]() -> int {
            std::string error;
            const bool written = writeImage(image, device, [this](double fraction) {
                Lingmo::base::EventLoop::current()->post([this, fraction] {
                    m_progress->setValue(fraction);
                });
            }, m_cancelled, &error);
            if (!written)
                return error == "cancelled" ? 4 : 2;
            if (!verify)
                return 0;
            Lingmo::base::EventLoop::current()->post([this] {
                m_status->setText(tr("Verifying the written data…"));
                m_status->setColor(Lingmo::ui::ColorId::Text);
                m_progress->setValue(0);
            });
            const bool verified = verifyImage(image, device, [this](double fraction) {
                Lingmo::base::EventLoop::current()->post([this, fraction] {
                    m_progress->setValue(fraction);
                });
            }, m_cancelled, &error);
            if (!verified)
                return error == "cancelled" ? 4 : 3;
            return 1;
        },
        [this](int result) {
            m_progress->setVisible(false);
            m_writeButton->setEnabled(true);
            m_status->setVisible(true);
            switch (result) {
            case 1:
                m_status->setText(tr("Image written and verified."));
                m_status->setColor(Lingmo::ui::ColorId::Text);
                break;
            case 2:
                m_status->setText(tr("Write failed or was cancelled."));
                m_status->setColor(Lingmo::ui::ColorId::DestructiveAction);
                break;
            case 3:
                m_status->setText(tr("Verification failed: the device does not match the image."));
                m_status->setColor(Lingmo::ui::ColorId::DestructiveAction);
                break;
            case 4:
                m_status->setText(tr("Write cancelled."));
                m_status->setColor(Lingmo::ui::ColorId::DestructiveAction);
                break;
            default:
                m_status->setText(tr("Image written successfully."));
                m_status->setColor(Lingmo::ui::ColorId::Text);
                break;
            }
        });
}

void WriterWindow::showMenu()
{
    m_localMenu = std::make_unique<Lingmo::ui::Menu>();
    Lingmo::ui::Menu& menu = *m_localMenu;
    menu.addItem(tr("Quit"), [] { Lingmo::ui::Application::instance()->quit(); });
    menu.addSeparator();
    Lingmo::ui::Menu* help = menu.addSubmenu(tr("Help"));
    help->addItem(tr("About Image Writer"), [this] { showAbout(); });
    menu.popupFor(m_menuButton, 4);
}

void WriterWindow::layoutContent(const Lingmo::ui::RectF& area)
{
    const double top = area.y;
    m_content->setGeometry({0, top, area.width, area.height});

    const double width = std::max(0.0, area.width - 2 * kSideMargin);
    double y = 24;

    m_imageLabel->setGeometry({kSideMargin, y, width, 20});
    y += 20 + 8;
    const Lingmo::ui::SizeF imageHint = m_imageButton->sizeHint();
    m_imageButton->setGeometry({kSideMargin, y, imageHint.width, imageHint.height});
    y += imageHint.height + kRowSpacing + 8;

    const Lingmo::ui::SizeF deviceLabelHint = m_deviceLabel->sizeHint();
    m_deviceLabel->setGeometry({kSideMargin, y, width, deviceLabelHint.height});
    y += deviceLabelHint.height + 8;
    const Lingmo::ui::SizeF deviceHint = m_deviceBox->sizeHint();
    const Lingmo::ui::SizeF refreshHint = m_refreshButton->sizeHint();
    m_deviceBox->setGeometry({kSideMargin, y, width - refreshHint.width - 8, deviceHint.height});
    m_refreshButton->setGeometry({kSideMargin + width - refreshHint.width, y, refreshHint.width, refreshHint.height});
    y += deviceHint.height + kRowSpacing + 8;

    const Lingmo::ui::SizeF writeHint = m_writeButton->sizeHint();
    m_writeButton->setGeometry({kSideMargin, y, writeHint.width, writeHint.height});
    y += writeHint.height + kRowSpacing;

    const Lingmo::ui::SizeF verifyHint = m_verify->sizeHint();
    m_verify->setGeometry({kSideMargin, y, width, verifyHint.height});
    y += verifyHint.height + kRowSpacing;

    if (m_progress->isVisible()) {
        const Lingmo::ui::SizeF progressHint = m_progress->sizeHint();
        m_progress->setGeometry({kSideMargin, y, width, progressHint.height});
        y += progressHint.height + kRowSpacing;
    }
    if (m_status->isVisible()) {
        const double h = m_status->heightForWidth(width);
        m_status->setGeometry({kSideMargin, y, width, h});
    }
}

} // namespace writer
