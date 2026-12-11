#pragma once
#include <string>
#include <vector>
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "ui/panels/canvas_damage.hpp"

// File drop onto the canvas: a highlight while a file is over it, and opening
// the file on drop (through the "Save changes?" question). The highlight covers
// the whole canvas, so changing it invalidates everything.
class CanvasDrop
{
public:
    CanvasDrop(AppState& state, CanvasDamageTracker& tracker) : state_(state), tracker_(tracker) {}
    CanvasDrop(const CanvasDrop&) = delete;
    CanvasDrop& operator=(const CanvasDrop&) = delete;

    bool hovering() const { return hover_; }

    void enter(bool hasFiles) { setHover(hasFiles); }
    void leave() { setHover(false); }
    void drop(const std::vector<std::string>& paths)
    {
        setHover(false);
        openDroppedGuarded(state_, paths);
    }

private:
    void setHover(bool on)
    {
        if (hover_ != on)
        {
            hover_ = on;
            tracker_.invalidateAll();
        }
    }

    AppState& state_;
    CanvasDamageTracker& tracker_;
    bool hover_ = false;
};
