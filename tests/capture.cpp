// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Headless preview: renders the image writer. UDisks2 needs the system bus,
// so the device list is empty headless; the capture shows the window chrome,
// the image chooser and the write controls.

#include "writerwindow.h"

#include "ui/application.h"
#include "ui/test_input.h"
#include "ui/theme.h"

#include <cstdlib>
#include <filesystem>
#include <string>

int main(int argc, char** argv)
{
    if (argc < 2)
        return 1;
    const std::string outDir = argv[1];
    const std::string image = argc > 2 ? argv[2] : "/tmp/test-image.iso";
    std::filesystem::create_directories(outDir);

    Lingmo::ui::Application app(argc, argv, Lingmo::ui::Application::Platform::Headless);
    Lingmo::ui::TestInput::setGlassAvailable(true);
    Lingmo::ui::Theme::setCurrent(Lingmo::ui::Theme::light());

    writer::WriterWindow window(image);
    window.window().setScale(1.0);
    window.show();

    auto& w = window.window();
    for (int i = 0; i < 4; ++i)
        w.grab();
    if (!w.grab().savePng(outDir + "/image-writer-light.png"))
        return 2;

    Lingmo::ui::Theme::setCurrent(Lingmo::ui::Theme::dark());
    writer::WriterWindow dark(image);
    dark.window().setScale(1.0);
    dark.show();
    auto& dw = dark.window();
    for (int i = 0; i < 4; ++i)
        dw.grab();
    if (!dw.grab().savePng(outDir + "/image-writer-dark.png"))
        return 3;

    return 0;
}
