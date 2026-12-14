// Tests for liteui_text::TextLayout. No window is opened.
// Link against liteui; see the build command in the chat.
#define LITEUI_IMPLEMENTATION
#include "liteui.hpp"

#include <cstdio>
#include <cstdlib>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif

using namespace liteui_text;

static int failures = 0, checks = 0;
#define CHECK(x)                                                               \
  do {                                                                         \
    ++checks;                                                                  \
    if (!(x)) {                                                                \
      ++failures;                                                              \
      std::printf("FAIL line %d: %s\n", __LINE__, #x);                         \
    }                                                                          \
  } while (0)

// Walks the text with next(); every stop must survive caret -> click -> index.
static void roundTrip(const TextLayout &t) {
  TextPosition p;
  for (int guard = 0; guard < 1000; ++guard) {
    const TextRect r = t.caretRect(p);
    const TextPosition hit = t.hitTest(r.x, r.y + r.height / 2);
    CHECK(t.caretRect(hit).x >= r.x - 0.6f && t.caretRect(hit).x <= r.x + 0.6f);
    CHECK(t.lineOf(hit) == t.lineOf(p));
    if (p.index >= t.text().size())
      return;
    const TextPosition n = t.next(p);
    CHECK(n.index > p.index);
    CHECK(t.previous(n).index == p.index);
    p = n;
  }
}

static int alphaAt(const TextBitmap &b, int x, int y) { // layout pixels
  x -= b.x, y -= b.y;
  if (x < 0 || y < 0 || x >= b.image.width || y >= b.image.height)
    return 0;
  return b.image.pixels[(size_t(y) * b.image.width + x) * 4 + 3];
}

static bool inkInRows(const TextBitmap &b, int from, int to) {
  for (int y = from; y < to; ++y)
    for (int x = b.x; x < b.x + b.image.width; ++x)
      if (alphaAt(b, x, y))
        return true;
  return false;
}

static void rasterTests() {
  TextFont font;
  font.size = 40;
  const Color red{200, 30, 10, 255};

  CHECK(TextLayout("", font).rasterize(red).image.width == 0);
  CHECK(TextLayout("   ", font).rasterize(red).image.width == 0);

  const TextLayout hi("HI", font);
  const TextBitmap one = hi.rasterize(red);
  CHECK(one.image.width > 20 && one.image.height > 20);
  CHECK(one.x >= -2 && one.x + one.image.width <= hi.width() + 2);
  CHECK(one.y >= 0 && one.y + one.image.height <= hi.height() + 1);
  bool colorOk = true;
  int solid = 0;
  for (size_t i = 0; i < one.image.pixels.size(); i += 4)
    if (one.image.pixels[i + 3] == 255) {
      ++solid;
      colorOk = colorOk && std::abs(one.image.pixels[i] - red.r) <= 1 &&
                std::abs(one.image.pixels[i + 1] - red.g) <= 1 &&
                std::abs(one.image.pixels[i + 2] - red.b) <= 1;
    }
  CHECK(solid > 50 && colorOk); // straight alpha, channels in RGBA order

  const TextBitmap two = hi.rasterize(red, 2.0f);
  CHECK(std::abs(two.image.width - 2 * one.image.width) <= 3);
  CHECK(std::abs(two.image.height - 2 * one.image.height) <= 3);

  const TextBitmap hard = hi.rasterize({0, 0, 0, 100}, 1.0f, false);
  bool onOff = true;
  for (size_t i = 3; i < hard.image.pixels.size(); i += 4)
    onOff = onOff && (hard.image.pixels[i] == 0 || hard.image.pixels[i] == 100);
  CHECK(onOff && hard.image.width > 0);

  TextFont under = font;
  under.underline = true;
  const TextBitmap u = TextLayout("HI", under).rasterize(red);
  CHECK(u.y + u.image.height > one.y + one.image.height);

  // Drawing follows the same line positions as the caret.
  TextFont tall = font;
  tall.lineHeight = 120;
  const TextBitmap lines = TextLayout("x\nx", tall).rasterize(red);
  CHECK(inkInRows(lines, 0, 120) && inkInRows(lines, 120, 240));
  CHECK(!inkInRows(lines, 100, 140));

  const TextLayout centered("HI", font, {400, TextAlign::Center});
  const TextBitmap mid = centered.rasterize(red);
  CHECK(mid.x >= centered.lines()[0].x - 2 && mid.x < 220);

  CHECK(TextLayout("\xD8\xB3\xD9\x84", font).rasterize(red).image.width > 0);

  bool threw = false;
  try {
    hi.rasterize(red, 100000.0f);
  } catch (const std::length_error &) {
    threw = true;
  }
  CHECK(threw);

  const std::vector<std::string> fonts = fontFamilies();
  CHECK(!fonts.empty() && std::is_sorted(fonts.begin(), fonts.end()));
  CHECK(std::adjacent_find(fonts.begin(), fonts.end()) == fonts.end());
  std::printf("%zu font families installed\n", fonts.size());
}

int main() {
#ifdef _MSC_VER // print assertions in the console instead of a dialog box
  _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
  std::setvbuf(stdout, nullptr, _IONBF, 0); // keep output if something aborts
  TextFont font;
  font.size = 20;

  { // empty text still has one line and a caret
    TextLayout t;
    CHECK(t.lines().size() == 1);
    CHECK(t.caretRect({}).height > 0);
    CHECK(t.hitTest(50, 50).index == 0);
    CHECK(t.next({}).index == 0 && t.previous({}).index == 0);
    CHECK(t.selectionRects(0, 0).empty());
  }
  { // newlines, including a trailing one
    TextLayout t("ab\n\ncd\n", font);
    CHECK(t.lines().size() == 4);
    if (t.lines().size() != 4)
      return EXIT_FAILURE; // the checks below index these lines
    CHECK(t.lines()[0].end == 2 && t.lines()[1].start == 3);
    CHECK(t.lines()[1].start == 3 && t.lines()[1].end == 3);
    CHECK(t.lines()[3].start == 7 && t.lines()[3].end == 7);
    CHECK(!t.lines()[0].wraps);
    CHECK(t.lineOf({2}) == 0 && t.lineOf({3}) == 1 && t.lineOf({7}) == 3);
    CHECK(t.lineEnd({0}).index == 2 && t.lineHome({5}).index == 4);
    CHECK(t.selectionRects(0, 5).size() == 3);
    roundTrip(t);
  }
  { // wrapping: one index, two screen places
    TextLayout t("hello world again", font, {70});
    CHECK(t.lines().size() == 3);
    if (t.lines().size() < 2)
      return EXIT_FAILURE;
    CHECK(t.lines()[0].wraps);
    const size_t edge = t.lines()[0].end;
    CHECK(edge == 6);
    CHECK(t.lineOf({edge, false}) == 1 && t.lineOf({edge, true}) == 0);
    CHECK(t.caretRect({edge, true}).x > t.caretRect({edge, false}).x);
    CHECK(t.lineEnd({0}) == (TextPosition{edge, true}));
    CHECK(t.hitTest(1000, 1) == (TextPosition{edge, true}));
    roundTrip(t);
  }
  { // accents, combining marks and emoji are never split
    const std::string s = "a\xC3\xA9" "e\xCC\x81\xF0\x9F\x98\x80z";
    TextLayout t(s, font);
    std::vector<size_t> stops{0};
    for (TextPosition p; p.index < s.size();)
      stops.push_back((p = t.next(p)).index);
    CHECK((stops == std::vector<size_t>{0, 1, 3, 6, 10, 11}));
    for (float x = -5; x < t.width() + 5; x += 0.5f) {
      const size_t i = t.hitTest(x, 1).index;
      CHECK(std::find(stops.begin(), stops.end(), i) != stops.end());
    }
    for (const TextCluster &c : t.clusters())
      CHECK(c.trailing > c.leading);
    roundTrip(t);
  }
  { // Devanagari: the vowel sign stays with its consonant
    TextLayout t("\xE0\xA4\xA8\xE0\xA4\xBF \xE0\xA4\xA8", font);
    CHECK(t.next({0}).index == 6);
    roundTrip(t);
  }
  { // right-to-left: the start of the text is on the right
    TextLayout t("\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85", font);
    CHECK(t.caretRect({0}).x > t.caretRect({t.text().size()}).x);
    CHECK(t.selectionRects(0, t.text().size()).size() == 1);
    roundTrip(t);
  }
  { // Latin ligatures can be entered
    TextLayout t("office", font);
    CHECK(t.clusters().size() == 6);
    for (size_t i = 0; i + 1 < 7; ++i)
      CHECK(t.caretRect({i + 1}).x > t.caretRect({i}).x);
  }
  { // alignment
    const TextLayout s("hi", font, {200, TextAlign::Start});
    const TextLayout c("hi", font, {200, TextAlign::Center});
    const TextLayout e("hi", font, {200, TextAlign::End});
    CHECK(s.caretRect({0}).x < 1);
    CHECK(c.caretRect({0}).x > 80 && c.caretRect({0}).x < 100);
    CHECK(e.caretRect({2}).x > 199 && e.caretRect({2}).x < 201);
    const TextLayout free("a\nlonger line", font, {-1, TextAlign::End});
    CHECK(free.caretRect({1}).x > free.caretRect({free.text().size()}).x - 1);
  }
  { // explicit line height
    TextFont f = font;
    f.lineHeight = 50;
    TextLayout t("a\nb\nc", f);
    if (t.lines().size() != 3)
      return EXIT_FAILURE;
    CHECK(t.lines()[2].y == 100 && t.height() == 150);
    CHECK(t.lines()[1].baseline > 50 && t.lines()[1].baseline < 100);
    CHECK(t.hitTest(0, 120).index == 4);
  }
  { // up and down keep the column through a short line
    TextLayout t("abcdefgh\nx\nabcdefgh", font);
    const float x = t.caretRect({6}).x;
    const TextPosition mid = t.moveLines({6}, 1, x);
    CHECK(mid.index == 10);
    CHECK(t.moveLines(mid, 1, x).index == 17);
    CHECK(t.moveLines({6}, -1, x).index == 0);
    CHECK(t.moveLines({17}, 1, x).index == t.text().size());
  }
  { // words
    TextLayout t("one two, three\nfour", font);
    CHECK(t.nextWord({0}).index == 4);
    CHECK(t.nextWord({4}).index == 7);
    CHECK(t.nextWord({7}).index == 9);
    CHECK(t.nextWord({14}).index == 15);
    CHECK(t.previousWord({9}).index == 7);
    CHECK(t.previousWord({7}).index == 4);
    CHECK(t.previousWord({15}).index == 14);
    CHECK(t.previousWord({14}).index == 9);
    CHECK(t.previousWord({0}).index == 0);
  }
  { // bad bytes are replaced one for one
    TextLayout t(std::string("a\xFF\0b\xC3", 5), font);
    CHECK(t.text() == "a??b?");
    roundTrip(t);
  }
  { // the old helper no longer splits a character
    TextStyle style;
    const std::string s = "\xC3\xA9\xC3\xA9";
    for (float x = 0; x < 40; x += 0.5f)
      CHECK(caretIndexForX(s, style, 20, FontWeight::Regular,
                           FontStyle::Normal, x) % 2 == 0);
  }

  rasterTests();

  std::printf("%d checks, %d failures\n", checks, failures);
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}