#pragma once
#include <vector>
#include "core/document/layer.hpp"
#include "core/raster/bitmap.hpp"

// The picture as it was at one moment, and the revision it had. A plain value that
// owns its pixels, so a worker thread can write it out while the user keeps
// drawing (see Artwork::snapshot). `bitmap` is the picture as seen (the layers put together);
// `layers` holds the layers themselves when they were asked for (a layered file), else it is empty.
struct ArtworkSnapshot
{
    Bitmap bitmap;
    unsigned revision = 0;
    std::vector<Layer> layers;
};
