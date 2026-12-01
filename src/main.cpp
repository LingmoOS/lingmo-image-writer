// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "writerwindow.h"

#include "base/i18n.h"
#include "ui/application.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--version") {
            std::puts("Lingmo Image Writer " IMAGE_WRITER_VERSION);
            return 0;
        }
        if (arg == "--help" || arg == "-h") {
            std::puts("Usage: lingmo-image-writer [IMAGE-FILE]");
            return 0;
        }
    }

    Lingmo::ui::Application app(argc, argv);
    app.setApplicationId("lingmo-image-writer");
    Lingmo::I18n::setDomain("lingmo-image-writer");

    std::string image;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] != '-') {
            image = argv[i];
            break;
        }
    }

    writer::WriterWindow window(image);
    window.show();
    return app.run();
}
