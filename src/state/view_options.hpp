#pragma once

// Which parts of the window the View tab shows: the pixel rulers, the pixel grid, the
// status bar and the thumbnail (navigator). A view setting like the zoom, never part
// of the document, and not saved with it. It has no liteui and no dependencies, so it
// is tested alone.
//
// Paint's defaults: the status bar on, the rest off.
//
// `revision()` changes only when a value really changes, so the canvas can repaint by
// comparing revisions like it does for the picture and the viewport (rule 8). The
// rulers and the status bar are their own views and read the values live.

enum class ViewOption
{
    Rulers,
    Gridlines,
    StatusBar,
    Thumbnail
};

class ViewOptions
{
public:
    bool rulers() const { return rulers_; }
    bool gridlines() const { return gridlines_; }
    bool statusBar() const { return statusBar_; }
    bool thumbnail() const { return thumbnail_; }

    bool get(ViewOption o) const
    {
        switch (o)
        {
        case ViewOption::Rulers: return rulers_;
        case ViewOption::Gridlines: return gridlines_;
        case ViewOption::StatusBar: return statusBar_;
        case ViewOption::Thumbnail: return thumbnail_;
        }
        return false;
    }

    void set(ViewOption o, bool on)
    {
        bool& v = slot(o);
        if (v == on)
            return;
        v = on;
        ++revision_;
    }
    void toggle(ViewOption o) { set(o, !get(o)); }

    // Bumped when a value changes.
    unsigned revision() const { return revision_; }

private:
    bool& slot(ViewOption o)
    {
        switch (o)
        {
        case ViewOption::Rulers: return rulers_;
        case ViewOption::Gridlines: return gridlines_;
        case ViewOption::Thumbnail: return thumbnail_;
        case ViewOption::StatusBar: break;
        }
        return statusBar_;
    }

    bool rulers_ = false;
    bool gridlines_ = false;
    bool statusBar_ = true;
    bool thumbnail_ = false;
    unsigned revision_ = 0;
};
