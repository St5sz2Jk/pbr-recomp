// Large pictures of the game's glyphs. A letter comes from an outline font (the one of the menu), stretched to the place that
// the letter takes in the game's font, so that every text keeps its layout. If the result does not look like the game's glyph,
// or the font does not have it (Japanese, symbols), the game's own picture is enlarged with smooth edges.
#include "platform.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <imstb_truetype.h>
#include <SDL3/SDL_filesystem.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
namespace {
constexpr int kSide = 32; // of the game's picture
constexpr float kStroke = 1.8f; // width of the upright strokes, in pixels of the game's picture
using Picture = float[kSide][kSide];
struct Box { float x0, y0, x1, y1; };
// The lines of the game's fonts, in rows of its picture, and how wide their small letters are compared with the outline font.
// All letters of a font stand on the same lines: when each was fitted by itself, words went up and down.
struct Lines { int height; bool outlined; float base, small, capital, wide; };
constexpr Lines kLines[] = {{13, false, 13.9f, 5.1f, 2.1f, 1.2f}, {18, false, 17.9f, 7.0f, 3.3f, 0.96f}, {22, false, 22.1f, 9.0f, 5.0f, 0.8f}, {18, true, 17.9f, 8.3f, 5.5f, 0.69f}};
const Lines* lines(int height, bool outlined) { for (auto& l : kLines) if (l.height == height && l.outlined == outlined) return &l; return nullptr; }
float row(const Lines& l, float y) { // of a height in the outline font
  constexpr float small = 1082, capital = 1456;
  const float all = (l.base - l.capital) / capital;
  if (y <= 0) return l.base - y * all;
  if (y <= small) return l.base - y * (l.base - l.small) / small;
  if (y <= capital) return l.small - (y - small) * (l.small - l.capital) / (capital - small);
  return l.capital - (y - capital) * all;
}
const stbtt_fontinfo* font() {
  static stbtt_fontinfo info; static std::vector<unsigned char> data;
  static const bool ok = [] {
    FILE* f = fopen((std::string(SDL_GetBasePath()) + "resources/Roboto-Medium.ttf").c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); data.resize(ftell(f)); rewind(f);
    const bool read = fread(data.data(), 1, data.size(), f) == data.size();
    fclose(f);
    return read && stbtt_InitFont(&info, data.data(), 0);
  }();
  return ok ? &info : nullptr;
}
// How well the letter in this box matches the game's picture: 1 = the same. "sum" has the sums of all pixels above and left.
float match(const Picture& p, const std::vector<unsigned>& sum, int w, int h, const Box& b) {
  float both = 0, own = 0, game = 0;
  auto at = [&](float x, float y) { return float(sum[std::clamp(int(y * h + 0.5f), 0, h) * (w + 1) + std::clamp(int(x * w + 0.5f), 0, w)]); };
  const float sx = 1 / (b.x1 - b.x0), sy = 1 / (b.y1 - b.y0), pixel = sx * w * sy * h * 255;
  for (int y = 0; y < kSide; y++) for (int x = 0; x < kSide; x++) {
    const float u0 = (x - b.x0) * sx, u1 = (x + 1 - b.x0) * sx, v0 = (y - b.y0) * sy, v1 = (y + 1 - b.y0) * sy;
    const float v = u1 <= 0 || v1 <= 0 || u0 >= 1 || v0 >= 1 ? 0 : (at(u1, v1) - at(u0, v1) - at(u1, v0) + at(u0, v0)) / pixel;
    both += v * p[y][x]; own += v * v; game += p[y][x] * p[y][x];
  }
  return own > 0 && game > 0 ? both / std::sqrt(own * game) : 0;
}
bool draw_letter(const stbtt_fontinfo* f, int g, Box box, float scale, int side, float stroke, float fontScale, std::vector<unsigned char>& out) {
  int fx0, fy0, fx1, fy1;
  stbtt_GetGlyphBox(f, g, &fx0, &fy0, &fx1, &fy1);
  int w, h, ox, oy;
  // The final size at once, so that the edges are sharp. Letters are stretched differently, and their strokes with them:
  // without a correction the m is thin and the l fat. So every upright stroke gets the width that it has in an unstretched
  // l of this font size: the letter is drawn narrower or wider, then its strokes grow or shrink to both sides.
  int lx0, ly0, lx1, ly1;
  stbtt_GetGlyphBox(f, stbtt_FindGlyphIndex(f, 'l'), &lx0, &ly0, &lx1, &ly1);
  const float stem = lx1 - lx0, sy = (box.y1 - box.y0) * scale / (fy1 - fy0);
  const float width = (box.x1 - box.x0) * scale;
  // As wide as in the game's fonts, and a bit finer in letters that are packed into little room (w, m) than in open ones
  const float room = std::clamp(std::pow(width / ((fx1 - fx0) * fontScale * scale), 0.4f), 0.84f, 1.08f);
  const float want = stroke * (fx1 - fx0 < stem * 1.6f ? 1 : room) * scale;
  float sx, grow; const float middle = (box.x0 + box.x1) / 2 * scale;
  if (fx1 - fx0 < stem * 1.6f) { sx = want / stem; grow = 0; } // l, i, !, a point: only a stroke
  else { sx = (width - want) / (fx1 - fx0 - stem); grow = want - stem * sx; }
  if (sx <= 0) return false;
  const int fine = 8; // steps in a pixel, across
  const float left = (middle - (fx1 - fx0) * sx / 2 - fx0 * sx) * fine, base = box.y1 * scale + fy0 * sy;
  const int il = std::floor(left), ib = std::floor(base);
  unsigned char* m = stbtt_GetGlyphBitmapSubpixel(f, sx * fine, sy, left - il, base - ib, g, &w, &h, &ox, &oy);
  if (!m) return false;
  const int steps = std::lround(std::fabs(grow) * fine), before = steps / 2, after = steps - before;
  // only the columns that the letter reaches
  const int first = std::max(0, (ox + il - after) / fine - 1), last = std::min(side, (ox + il + w + before) / fine + 2);
  const int from = first * fine - before, count = (last - first) * fine + steps;
  std::vector<unsigned char> line(count), next(count);
  for (int y = 0; y < h; y++) {
    const int ty = y + oy + ib;
    if (ty < 0 || ty >= side) continue;
    std::fill(line.begin(), line.end(), 0);
    for (int x = 0; x < w; x++) if (const int to = x + ox + il - from; to >= 0 && to < count) line[to] = m[y * w + x];
    // The largest or smallest of steps + 1 neighbours, by doubling the reach
    for (int reach = 1; reach < steps + 1;) {
      const int by = std::min(reach, steps + 1 - reach);
      for (int x = 0; x + by < count; x++) next[x] = grow > 0 ? std::max(line[x], line[x + by]) : std::min(line[x], line[x + by]);
      for (int x = std::max(0, count - by); x < count; x++) next[x] = line[x];
      line.swap(next); reach += by;
    }
    for (int x = first; x < last; x++) {
      int sum = 0;
      for (int i = 0; i < fine; i++) sum += line[(x - first) * fine + i];
      out[ty * side + x] = sum / fine;
    }
  }
  stbtt_FreeBitmap(m, nullptr);
  return true;
}
// The width of the upright strokes of a letter, in the outline font
float stem_width(const stbtt_fontinfo* f) { int x0, y0, x1, y1; stbtt_GetGlyphBox(f, stbtt_FindGlyphIndex(f, 'l'), &x0, &y0, &x1, &y1); return x1 - x0; }
bool letter(const Picture& p, unsigned code, int scale, float fontScale, const Lines* on, std::vector<unsigned char>& out) {
  const stbtt_fontinfo* f = font();
  const int g = f ? stbtt_FindGlyphIndex(f, code) : 0;
  int fx0, fy0, fx1, fy1;
  if (!g || !stbtt_GetGlyphBox(f, g, &fx0, &fy0, &fx1, &fy1) || fx1 <= fx0 || fy1 <= fy0) return false;
  // The place of the game's glyph: whole rows and columns, and the covered part of the outer ones
  float columns[kSide]{}, rows[kSide]{};
  for (int y = 0; y < kSide; y++) for (int x = 0; x < kSide; x++) { columns[x] = std::max(columns[x], p[y][x]); rows[y] = std::max(rows[y], p[y][x]); }
  auto ends = [](const float* v, float& lo, float& hi) {
    int a = 0, b = kSide - 1;
    while (a < kSide && v[a] < 0.2f) a++;
    while (b >= 0 && v[b] < 0.2f) b--;
    if (a > b) return false;
    lo = a + 1 - v[a]; hi = b + v[b];
    if (hi - lo < 0.5f) { lo = a; hi = b + 1; }
    return true;
  };
  Box box;
  if (!ends(columns, box.x0, box.x1) || !ends(rows, box.y0, box.y1)) return false;
  int w, h, ox, oy;
  const float size = stbtt_ScaleForPixelHeight(f, 128);
  unsigned char* large = stbtt_GetGlyphBitmap(f, size, size, g, &w, &h, &ox, &oy);
  if (!large) return false;
  std::vector<unsigned> sum((w + 1) * (h + 1));
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) sum[(y + 1) * (w + 1) + x + 1] = large[y * w + x] + sum[y * (w + 1) + x + 1] + sum[(y + 1) * (w + 1) + x] - sum[y * (w + 1) + x];
  stbtt_FreeBitmap(large, nullptr);
  auto fit = [&](Box& box, std::initializer_list<float Box::*> edges) {
    float best = match(p, sum, w, h, box);
    for (float step = 0.4f; step > 0.08f; step /= 2) for (int round = 0; round < 3; round++) for (float Box::*edge : edges) for (float d : {-step, step}) {
      Box b = box; b.*edge += d;
      if (b.x1 - b.x0 < 0.5f || b.y1 - b.y0 < 0.5f || b.x0 < 0 || b.y0 < 0) continue;
      if (const float m = match(p, sum, w, h, b); m > best) { best = m; box = b; }
    }
    return best;
  };
  bool placed = false;
  if (on) {
    Box b = box; b.y0 = row(*on, fy1); b.y1 = row(*on, fy0);
    if (fit(b, {&Box::x0, &Box::x1}) >= 0.78f) { box = b; placed = true; }
  }
  // signs and accents can be elsewhere in the game's font
  if (!placed && fit(box, {&Box::x0, &Box::x1, &Box::y0, &Box::y1}) < 0.85f) return false;
  // The arms of these are much longer in the game's font, to fill its wide places. Stretched that far they look wrong.
  if (on && (code == 'r' || code == 'f' || code == 't' || code == 'j')) {
    const float most = (fx1 - fx0) * fontScale * on->wide * 1.08f, over = box.x1 - box.x0 - most;
    if (over > 0) { box.x0 += over * 0.35f; box.x1 = box.x0 + most; }
  }
  return draw_letter(f, g, box, scale, kSide * scale, std::min(kStroke, 0.9f * stem_width(f) * fontScale), fontScale, out);
}
// The game's picture enlarged: a smooth surface through its pixels, cut at one height
void smooth(const Picture& p, int scale, std::vector<unsigned char>& out) {
  const int fine = 4, n = kSide * scale * fine;
  std::vector<float> across(kSide * n), weights(n * 4); std::vector<int> from(n);
  for (int i = 0; i < n; i++) {
    const float at = (i + 0.5f) / (scale * fine) - 0.5f; from[i] = std::floor(at) - 1;
    for (int k = 0; k < 4; k++) { const float t = std::fabs(at - (from[i] + k)); weights[i * 4 + k] = t < 1 ? (4 - 6 * t * t + 3 * t * t * t) / 6 : t < 2 ? (2 - t) * (2 - t) * (2 - t) / 6 : 0; }
  }
  auto pixel = [&](int y, int x) { return x < 0 || x >= kSide ? 0 : p[y][x]; };
  for (int y = 0; y < kSide; y++) for (int i = 0; i < n; i++) for (int k = 0; k < 4; k++) across[y * n + i] += weights[i * 4 + k] * pixel(y, from[i] + k);
  const int side = kSide * scale;
  std::vector<int> count(side * side);
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    float v = 0;
    for (int k = 0; k < 4; k++) if (const int y = from[j] + k; y >= 0 && y < kSide) v += weights[j * 4 + k] * across[y * n + i];
    count[j / fine * side + i / fine] += v > 0.4f;
  }
  for (int i = 0; i < side * side; i++) out[i] = count[i] * 255 / (fine * fine);
}
}
// The dark edge around the letters of the outlined font: how far each texel is from the letter (squares of distances, first
// down the columns, then along the rows)
void outline(const std::vector<unsigned char>& cover, int side, float radius, std::vector<float>& out) {
  const int reach = std::ceil(radius) + 1; const float far = reach * 2.f;
  std::vector<float> down(side * side);
  for (int x = 0; x < side; x++) {
    float d = far;
    for (int y = 0; y < side; y++) { const float c = cover[y * side + x] / 255.f; d = c > 0 ? 1 - c : std::min(far, d + 1); down[y * side + x] = d; }
    d = far;
    for (int y = side - 1; y >= 0; y--) { const float c = cover[y * side + x] / 255.f; d = c > 0 ? 1 - c : std::min(far, d + 1); down[y * side + x] = std::min(down[y * side + x], d); }
  }
  for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
    float least = far * far;
    for (int i = std::max(0, x - reach); i <= std::min(side - 1, x + reach); i++) { const float d = down[y * side + i]; least = std::min(least, d * d + float((x - i) * (x - i))); }
    out[y * side + x] = std::clamp(radius - std::sqrt(least) + 0.5f, 0.f, 1.f);
  }
}
// "pixels": 32 rows of 32 pixels, two in a byte. "out": a texture of (32 * scale)^2 texels as the Wii has them: blocks of 4x4,
// for each texel how opaque and how bright it is.
void pc_draw_glyph(const unsigned char* pixels, unsigned code, int scale, int fontHeight, unsigned char* out) {
  // The colors of the fonts: 12 to 15 are one white, less and less opaque. The outlined font has 11 for the letter, 3 for its
  // dark edge, 4 to 10 between them, and 1 and 2 where the edge ends.
  static const float opaque[16] = {0, 2 / 7.f, 4 / 7.f, 6 / 7.f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 6 / 7.f, 4 / 7.f, 2 / 7.f};
  static const unsigned char bright[16] = {17, 17, 17, 17, 16, 33, 66, 99, 132, 165, 198, 231, 231, 231, 231, 231};
  const int side = kSide * scale;
  Picture p; bool outlined = false;
  auto value = [&](int y, int x) { return pixels[y * 16 + x / 2] >> (x & 1 ? 0 : 4) & 15; };
  for (int y = 0; y < kSide; y++) for (int x = 0; x < kSide; x++) { const int v = value(y, x); p[y][x] = opaque[v]; outlined |= v && v < 12; }
  if (outlined) for (int y = 0; y < kSide; y++) for (int x = 0; x < kSide; x++) { const int v = value(y, x); p[y][x] = v < 4 ? 0 : (bright[v] - 16) / 215.f; }
  std::vector<unsigned char> cover(side * side);
  const float fontScale = fontHeight * 0.77f / 1456; const Lines* on = lines(fontHeight, outlined);
  // "Lv." and "HP" are one glyph each: letter by letter, each from its own columns
  static const struct { int height; unsigned code; bool outlined; const char* text; int ends[3]; } signs[] = {
    {18, 0x2502, false, "Lv.", {8, 15, kSide}}, {18, 0x2502, true, "Lv.", {7, 13, kSide}}, {18, 0x2534, false, "HP", {9, kSide}}};
  bool drawn = false;
  for (auto& sign : signs) if (sign.height == fontHeight && sign.code == code && sign.outlined == outlined) {
    drawn = true;
    for (int i = 0; sign.text[i] && drawn; i++) {
      Picture part{}; std::vector<unsigned char> one(side * side);
      for (int y = 0; y < kSide; y++) for (int x = i ? sign.ends[i - 1] : 0; x < sign.ends[i]; x++) part[y][x] = p[y][x];
      drawn = letter(part, sign.text[i], scale, fontScale, on, one);
      for (int k = 0; k < side * side; k++) cover[k] = std::max(cover[k], one[k]);
    }
    if (!drawn) std::fill(cover.begin(), cover.end(), 0);
  }
  if (!drawn && !letter(p, code, scale, fontScale, on, cover)) smooth(p, scale, cover);
  std::vector<float> edge(outlined ? side * side : 0);
  if (outlined) outline(cover, side, 1.9f * scale, edge);
  for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
    unsigned char* to = out + 2 * ((y / 4 * (side / 4) + x / 4) * 16 + y % 4 * 4 + x % 4);
    const int c = cover[y * side + x];
    to[0] = outlined ? std::max(c, int(edge[y * side + x] * opaque[3] * 255)) : c;
    to[1] = outlined ? 16 + 215 * c / 255 : 231;
  }
}

// A letter of the font that the game has as polygons: "box" is its place in a square texture of "side" texels, "stroke" the width
// of an upright stroke. Returns 0 if the outline font does not have it.
int pc_draw_letter(unsigned code, const float box[4], float stroke, int side, unsigned char* out) {
  const stbtt_fontinfo* f = font();
  const int g = f ? stbtt_FindGlyphIndex(f, code) : 0;
  int x0, y0, x1, y1;
  if (!g || !stbtt_GetGlyphBox(f, g, &x0, &y0, &x1, &y1) || x1 <= x0 || y1 <= y0) return 0;
  std::vector<unsigned char> cover(side * side);
  const float wide = (box[2] - box[0]) / (x1 - x0);
  if (!draw_letter(f, g, {box[0], box[1], box[2], box[3]}, 1, side, stroke, wide, cover)) return 0;
  for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
    unsigned char* t = out + ((y / 4 * (side / 4) + x / 4) * 16 + (y % 4 * 4 + x % 4)) * 2;
    t[0] = cover[y * side + x]; t[1] = 255;
  }
  return 1;
}
