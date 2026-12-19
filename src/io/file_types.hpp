#pragma once
#include <string>
#include <vector>

// The file types the Open and Save dialogs list, as plain names and patterns (the UI turns them
// into the platform picker's filters). Kept here, next to the formats, so there is one list and
// a test checks it against what `imagefile` really reads and writes.
//
// The save list is the "Save as type" dropdown: the name the user types or the type chosen puts the
// extension on the file, and the extension decides the format (imagefile::formatForPath). The four
// BMP types share .bmp, so a BMP asks which one after the name is picked (Save options).
struct FileType
{
    std::string name;
    std::string pattern; // ';'-separated globs, "*.png;*.jpg"
};

// What Save As offers, in the order of the dropdown; the first is the default.
inline std::vector<FileType> saveFileTypes()
{
    return {{"PNG", "*.png"},
            {"JPEG", "*.jpg;*.jpeg"},
            {"Bitmap (BMP)", "*.bmp;*.dib"},
            {"GIF", "*.gif"},
            {"TIFF", "*.tif;*.tiff"},
            {"OpenRaster (keeps layers)", "*.ora"}};
}

// What Open offers: every picture first, then each type, then the old strokes file.
inline std::vector<FileType> openFileTypes()
{
    return {{"All pictures", "*.png;*.jpg;*.jpeg;*.bmp;*.dib;*.gif;*.tif;*.tiff;*.ora;*.litepaint"},
            {"PNG", "*.png"},
            {"JPEG", "*.jpg;*.jpeg"},
            {"Bitmap (BMP)", "*.bmp;*.dib"},
            {"GIF", "*.gif"},
            {"TIFF", "*.tif;*.tiff"},
            {"OpenRaster (keeps layers)", "*.ora"},
            {"Old LitePaint files", "*.litepaint"}};
}

// Appended by the picker when the typed name has none of the listed extensions.
inline constexpr const char* kDefaultSaveExtension = "png";
