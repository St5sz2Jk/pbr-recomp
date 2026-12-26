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

// The labels of types and conditions are small pictures of a button with a word. These are the words, by a checksum of the
// picture, so that those that a mod has changed stay as they are.
static const struct { unsigned sum; char word[12]; } kLabels[] = {
  {0x97e4711a, "BRN"}, {0x5731b8fe, "FNT"}, {0x2a7aa42b, "FRZ"}, {0xccb1e884, "PAR"}, {0x1a11cea0, "PSN"}, {0x5b482727, "SLP"},
  {0x8b5d31da, "BUG"}, {0x04e42528, "DRAGON"}, {0x6c209417, "ELECTR"}, {0x0e58a958, "DARK"}, {0xf121a2eb, "FIGHT"}, {0x6573e656, "FIRE"},
  {0xb7bdad76, "FLYING"}, {0x3e8f547f, "GHOST"}, {0x78348195, "GRASS"}, {0x88edc095, "GROUND"}, {0x35001f02, "?\??"}, {0x5692881d, "ICE"},
  {0x5c30bb2b, "NORMAL"}, {0x3968ffce, "POISON"}, {0x262c3fd9, "PSYCHC"}, {0x42b1319b, "ROCK"}, {0xe042b306, "STEEL"}, {0x2c3bcaf4, "WATER"},
  {0x3665a3b1, "BRU"}, {0x953bd4f7, "KO"}, {0x4e84fb67, "GEL"}, {0x34edea51, "PAR"}, {0xcfa2e9ef, "PSN"}, {0x0551a383, "SOM"},
  {0xa2bd9b7c, "INSECTE"}, {0x59b27910, "DRAGON"}, {0xf21d666a, "ELECTRIK"}, {0xc8f9b637, "TENEBRES"}, {0xa2cd50c7, "COMBAT"}, {0x7044f3d3, "FEU"},
  {0x7d6af13f, "VOL"}, {0x231378ae, "SPECTRE"}, {0x8bf22a7d, "PLANTE"}, {0x397b9819, "SOL"}, {0x3a46f91c, "?\??"}, {0x7248d899, "GLACE"},
  {0x74850869, "NORMAL"}, {0x85bd2f3e, "POISON"}, {0x0af48c05, "PSY"}, {0x52d186da, "ROCHE"}, {0x3b25db96, "ACIER"}, {0x14ca29d7, "EAU"},
  {0x422fcfca, "BRT"}, {0x5750a38d, "BSG"}, {0x77d21541, "GFR"}, {0xed621dd8, "GIF"}, {0x835b21db, "SLF"}, {0xb9b2e703, "K\304FER"},
  {0x00f1b2de, "DRACHEN"}, {0x7b1448ed, "ELEKTRO"}, {0xc7903d57, "UNLICHT"}, {0x485d455a, "KAMPF"}, {0xde9f0293, "FEUER"}, {0x9897e541, "FLUG"},
  {0x76a136b2, "GEIST"}, {0x9571c173, "PFLANZE"}, {0x56d94bd5, "BODEN"}, {0x6b5adb0b, "?\??"}, {0x3322f526, "EIS"}, {0x6ca48e03, "NORMAL"},
  {0xe33a4eda, "GIFT"}, {0x85f7593b, "PSYCHO"}, {0x87e6e06a, "GESTEIN"}, {0x21ff472e, "STAHL"}, {0x27e55831, "WASSER"}, {0x0d712328, "BRU"},
  {0x8f8991c4, "PAR"}, {0x4b71aeb5, "VLN"}, {0xc526b3a9, "DRM"}, {0xec590243, "COLEOTT."}, {0xbca014ac, "DRAGO"}, {0x27182f6b, "ELETTRO"},
  {0x4bee0b14, "BUIO"}, {0x15bb6bc2, "LOTTA"}, {0xe8711259, "FUOCO"}, {0x8e78cbd3, "VOLANTE"}, {0x6daf4bcb, "SPETTRO"}, {0xe21361de, "ERBA"},
  {0xfc6efd80, "TERRA"}, {0xd64e21a9, "GHIACCIO"}, {0xf18ba695, "NORMALE"}, {0x48372518, "VELENO"}, {0xec948243, "PSICO"}, {0x0c42d03b, "ROCCIA"},
  {0xac433487, "ACCIAIO"}, {0x5a675a38, "ACQUA"}, {0xc2407214, "QUE"}, {0x62e4ffc3, "DEB"}, {0xcc7518a8, "CON"}, {0xccac3de5, "ENV"},
  {0x7976e7c7, "DOR"}, {0xdb9f7068, "BICHO"}, {0xcaf85f1e, "DRAG\323N"}, {0x35396277, "EL\311CT"}, {0xb0db4be8, "SINIE"}, {0x4430b56a, "LUCHA"},
  {0x28758d50, "FUEGO"}, {0xfe4a1f22, "VOLAD"}, {0x8799ffd8, "FANT"}, {0x38d374b9, "PLANTA"}, {0x656d5cbf, "TIERRA"}, {0xc5dd6fdf, "(?)"},
  {0x931f685f, "HIELO"}, {0x67e91fa6, "VENENO"}, {0xe868969a, "PS\315Q"}, {0x25dc00f7, "ROCA"}, {0xbe3ac068, "ACERO"}, {0x330b0564, "AGUA"}};
const char* pc_label_word(const unsigned char* data, int size) {
  unsigned sum = 2166136261u;
  for (int i = 0; i < size; i++) sum = (sum ^ data[i]) * 16777619u;
  for (auto& l : kLabels) if (l.sum == sum) return l.word;
  return nullptr;
}
namespace {
struct Color { float r = 0, g = 0, b = 0; };
Color operator+(Color a, Color b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
Color operator*(Color a, float f) { return {a.r * f, a.g * f, a.b * f}; }
Color mix(Color a, Color b, float t) { return a * (1 - t) + b * t; }
float light(Color c) { return std::min({c.r, c.g, c.b}); }
// The Wii's compressed textures: blocks of 8x8, in them four of 4x4 with two colors and two between them
std::vector<Color> read_cmpr(const unsigned char* p, int w, int h) {
  std::vector<Color> all(w * h);
  for (int y = 0; y < h; y += 8) for (int x = 0; x < w; x += 8) for (int k = 0; k < 4; k++, p += 8) {
    const unsigned a = p[0] << 8 | p[1], b = p[2] << 8 | p[3];
    auto color = [](unsigned v) { return Color{(v >> 11) * 255 / 31.f, (v >> 5 & 63) * 255 / 63.f, (v & 31) * 255 / 31.f}; };
    const Color c[4] = {color(a), color(b), a > b ? mix(color(a), color(b), 1 / 3.f) : mix(color(a), color(b), 0.5f), mix(color(a), color(b), 2 / 3.f)};
    for (int r = 0; r < 4; r++) for (int i = 0; i < 4; i++) {
      const int tx = x + (k & 1) * 4 + i, ty = y + (k >> 1) * 4 + r;
      if (tx < w && ty < h) all[ty * w + tx] = c[p[4 + r] >> (6 - 2 * i) & 3];
    }
  }
  return all;
}
}
// Draws a label anew, "scale" times as large: "data" is the game's picture of w x h texels, "out" an RGBA8 texture of the Wii,
// with rows and columns filled up to a multiple of 4. Returns 0 if there is no outline font.
int pc_draw_label(const unsigned char* data, int w, int h, const char* word, int scale, unsigned char* out) {
  const stbtt_fontinfo* f = font();
  if (!f) return 0;
  const std::vector<Color> p = read_cmpr(data, w, h);
  auto at = [&](int x, int y) { return p[y * w + x]; };
  auto row = [&](int y, float t) { return mix(at(3, y), at(w - 4, y), t); };
  auto column = [&](int x, int from, int to) { Color c; for (int y = from; y <= to; y++) c = c + at(x, y) * (1.f / (to - from + 1)); return c; };
  // Beside the word the button is empty: its colors at the four corners, and the light and dark rims
  Color body[4] = {column(2, 4, 6), column(w - 3, 4, 6), column(2, h - 6, h - 4), column(w - 3, h - 6, h - 4)};
  auto sum = [](Color c) { return c.r + c.g + c.b; };
  if (w == 64) { // those of the types have one color. A long word may reach some of these places: its letters and their dark
    // edge make the color grayer or darker, so the strongest one is that of the button
    auto strength = [&](Color c) { return 2 * (std::max({c.r, c.g, c.b}) - light(c)) + sum(c) / 6; };
    Color best = body[0];
    for (int x : {2, 3, w - 4, w - 3}) for (int y = 4; y <= 14; y++) if (const Color c = (at(x, y) + at(x, std::min(y + 1, 14))) * 0.5f; strength(c) > strength(best)) best = c;
    for (Color& c : body) c = best;
  }
  const Color left = column(0, 4, h - 5), right = column(w - 1, 4, h - 5);
  // The word: capital letters in rows 4 to 11, a dark edge around them
  constexpr float top = 4, base = 12, capital = 1456, stroke = 1.45f;
  float x0 = w, x1 = 0; Color dark; int darks = 0; float least = 255;
  for (int y = 4; y < 12; y++) for (int x = 4; x < w - 4; x++) least = std::min(least, sum(at(x, y)) / 3);
  for (int y = 4; y < 12; y++) for (int x = 3; x < w - 3; x++) {
    const Color c = at(x, y); const float mean = sum(c) / 3;
    if (light(c) > 195 && light(c) > light(mix(body[0], body[1], float(x) / w)) + 40) { x0 = std::min<float>(x0, x); x1 = std::max<float>(x1, x + 1); }
    if (mean < least + 14) { dark = dark + c; darks++; }
  }
  dark = dark * (1.f / std::max(darks, 1));
  std::vector<int> glyphs; float natural = 0;
  for (const char* c = word; *c; c++) {
    int a, b, c2, d; const int g = stbtt_FindGlyphIndex(f, (unsigned char)*c);
    if (!g || !stbtt_GetGlyphBox(f, g, &a, &b, &c2, &d)) return 0;
    glyphs.push_back(g); natural += c2 - a;
  }
  if (x1 <= x0) return 0;
  if (w == 64) { const float half = std::clamp(std::max(w / 2.f - x0, x1 - w / 2.f), 1.f, w / 2.f - 3); x0 = w / 2.f - half; x1 = w / 2.f + half; } // in the middle
  // As wide as the game's word, with at least 0.9 texels between the letters
  const int count = glyphs.size(), side = w * scale; const float unit = (base - top) / capital;
  float stretch = unit * 1.12f, gap = count > 1 ? (x1 - x0 - natural * stretch) / (count - 1) : 0;
  if (gap < 0.9f && count > 1) { gap = 0.9f; stretch = (x1 - x0 - gap * (count - 1)) / natural; }
  if (count == 1) x0 = (x0 + x1 - natural * stretch) / 2;
  std::vector<unsigned char> cover(side * side); std::vector<float> edge(side * side);
  float x = x0;
  for (int g : glyphs) {
    int a, b, c, d; stbtt_GetGlyphBox(f, g, &a, &b, &c, &d);
    const float width = (c - a) * stretch, up = std::min(d * unit, base - 2.2f); // accents are pressed into the button
    std::vector<unsigned char> one(side * side);
    if (draw_letter(f, g, {x, base - up, x + width, base - b * unit}, scale, side, stroke, stretch, one)) for (int i = 0; i < side * side; i++) cover[i] = std::max(cover[i], one[i]);
    x += width + gap;
  }
  outline(cover, side, 1.5f * scale, edge);
  const int W = w * scale, H = h * scale, W4 = (W + 3) & ~3, H4 = (H + 3) & ~3;
  for (int ty = 0; ty < H4; ty++) for (int tx = 0; tx < W4; tx++) {
    const int px = std::min(tx, W - 1), py = std::min(ty, H - 1);
    const float u = (px + 0.5f) / scale, v = (py + 0.5f) / scale, s = std::clamp((u - 2.5f) / (w - 5), 0.f, 1.f), t = std::clamp((v - 5.5f) / (h - 11), 0.f, 1.f);
    // How far inside the rounded button, and which rim is next
    constexpr float round = 2.6f;
    const float dx = std::fabs(u - w / 2.f) - (w / 2.f - round), dy = std::fabs(v - h / 2.f) - (h / 2.f - round);
    const float ox = std::max(dx, 0.f), oy = std::max(dy, 0.f), length = std::sqrt(ox * ox + oy * oy);
    const float inside = round - (length > 0 ? length : std::max(dx, dy));
    const float across = length > 0 ? ox * ox / (length * length) : dx > dy ? 1 : 0;
    Color c = mix(mix(body[0], body[1], s), mix(body[2], body[3], s), t);
    const Color rim = mix(v < h / 2.f ? row(0, s) : row(h - 1, s), u < w / 2.f ? left : right, across);
    const float r = std::clamp((2.1f - inside) / 1.4f, 0.f, 1.f);
    c = mix(c, rim, r * r * (3 - 2 * r));
    const int i = py * side + px;
    c = mix(mix(c, dark, edge[i]), Color{236, 236, 236}, cover[i] / 255.f);
    unsigned char* block = out + (ty / 4 * (W4 / 4) + tx / 4) * 64 + (ty % 4 * 4 + tx % 4) * 2;
    block[0] = std::lround(std::clamp(inside * scale + 0.5f, 0.f, 1.f) * 255); block[1] = std::lround(c.r); block[32] = std::lround(c.g); block[33] = std::lround(c.b);
  }
  return 1;
}
