#pragma once
#include <string>
#include "liteui.hpp"
#include "core/info/app_info.hpp"
#include "io/config_folder.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/button.hpp"

// Help > About LitePaint: the name, the version and what built it, the licence, the project page and
// the folder the settings and recovery copies are kept in (the three things a bug report needs). A
// modal layer like the others, shown while Overlay::About is open; Close and Escape close it.
//
// zIndex 192: over Resize and Properties (190), under the start-up question (195) and the
// "Save changes?" question (200), as the order of `Overlay` says. Pinned in memory (no copy/move).
class AboutDialog
{
public:
    explicit AboutDialog(AppState& state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 192;
        overlay_.style.display = [&state] { return state.overlays().isOpen(Overlay::About) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        // Modal: nothing underneath sees a press or the wheel while it is up.
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 10;
        panel.style.width = Size::pixel(440);
        panel.style.padding = EdgeInsets{20, 22, 18, 22};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};

        const Color bright{240, 240, 242}, normal{200, 200, 205}, dim{150, 150, 158};
        const auto line = [&panel](const std::string& text, float size, Color color) {
            Text t;
            t.label = text;
            t.fontSize = size;
            t.color = color;
            panel.addChild(t);
        };

        line(appinfo::kName, 24, bright);
        line(std::string("Version ") + appinfo::kVersion + "  (" + appinfo::platformText() + ", " + appinfo::compilerText() + ")",
             13, dim);
        line("A lightweight paint program for Windows and Linux, written in C++23 on LiteUI.", 14, normal);
        line(std::string(appinfo::kLicense) + ". " + appinfo::kCopyright + ".", 13, normal);
        line(appinfo::kUrl, 13, Color{110, 170, 235});

        // Where the program keeps what it remembers: the settings and the recovery copies. Worked out
        // once, here (it reads the environment); nothing when no home folder could be found.
        std::string where = "not available (no home folder)";
        if (const auto folder = configdir::folder())
        {
            const auto utf8 = folder->u8string(); // not string(): on Windows that is the ANSI code page
            where.assign(reinterpret_cast<const char*>(utf8.data()), utf8.size());
        }
        line("Settings and recovery copies: " + where, 12, dim);

        View row;
        row.style.direction = FlexDirection::Row;
        row.style.justifyContent = Justify::End;
        row.style.margin = EdgeInsets{8, 0, 0, 0};
        row.addChild(makeButton("Close", Color{0, 110, 200}, Color{20, 130, 225},
                                [&state](auto&&...) { state.closeOverlay(Overlay::About); }));
        panel.addChild(std::move(row));

        overlay_.addChild(std::move(panel));
    }
    AboutDialog(const AboutDialog&) = delete;
    AboutDialog& operator=(const AboutDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
