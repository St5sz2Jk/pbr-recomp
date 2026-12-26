#pragma once
// Turns the Wii's structures in a file into the PC's byte order, in place.
//
// The structures of files have 4-byte pointers (FILE_PTR in the decomp's pc/file_data.hpp), so they look the same on both.
// Reader follows the layout of the Wii's compiler; the fields are listed in order, and each is checked to be at the address
// that the PC's compiler expects. The pointers stay offsets: the game's own loaders turn them into addresses.
#include "pc/file_data.hpp"
#include <cstring>
#include <revolution.h>

extern u8 *sBase; // the file
extern u32 sSize;
void outside(u32 from, u32 to);                   // notes a pointer behind the end of the file
void startFile(void *file, u32 size);
void endFile(u32 fsysId, u32 fileId);             // reports what was wrong
bool firstVisit(u32 offset);                      // false when the structure there was converted already
// While it lives, offsets count from a place inside the file
class FilePart {
    u32 mStart;
public:
    explicit FilePart(void *start);
    ~FilePart();
};
void sw(void *p, u32 n);                          // converts one value, once
void words(void *p, u32 count);
void halves(void *p, u32 count);
void markBytes(void *p, u32 count);

class Reader {
    u32 mAt;
    u32 step(const void *x, u32 size) {
        mAt = (mAt + size - 1) & ~(size - 1);
        u32 at = mAt;
        mAt += size;
        if (x != sBase + at) OSPanic(__FILE__, __LINE__, "a structure does not fit the file: offset %x, field at %x", at, (u32)((const u8 *)x - sBase));
        if (mAt > sSize) OSPanic(__FILE__, __LINE__, "a structure is behind the end of the file");
        return at;
    }
public:
    explicit Reader(u32 offset) : mAt(offset) {}
    u32 at() const { return mAt; }
    void skip(u32 bytes) { mAt += bytes; }
    // values; enums have 4 bytes, as with the game's compiler
    template <class T> Reader &operator()(T &x) { step(&x, sizeof(T)); sw(&x, sizeof(T)); return *this; }
    // bytes in their order: colors, u8 arrays
    Reader &bytes(void *x, u32 count) { markBytes(x, count); mAt += count; return *this; }
    // a pointer; the result is what it points to
    template <class T> T *raw(T *FILE_PTR &x) {
        (*this)(*(u32 *)&x);
        u32 o = *(u32 *)&x;
        if (o >= sSize) { outside((u8 *)&x - sBase, o); *(u32 *)&x = o = 0; }
        return o ? (T *)(sBase + o) : NULL;
    }
};
// Converts count structures of type T, each with read(Reader &, T *).
template <class T> T *build(Reader &r, T *FILE_PTR &x, void (*read)(Reader &, T *), u32 count = 1) {
    T *p = r.raw(x);
    if (!p || !count) return NULL;
    u32 o = (u8 *)p - sBase;
    if (firstVisit(o)) { Reader in(o); for (u32 i = 0; i < count; i++) read(in, p + i); }
    return p;
}
template <class T> void buildList(Reader &r, T *FILE_PTR *FILE_PTR &x, void (*read)(Reader &, T *), u32 count) {
    if (!count) { r(*(u32 *)&x); *(u32 *)&x = 0; return; } // the pointer can be a leftover
    T *FILE_PTR *list = r.raw(x);
    if (!list) return;
    Reader in((u8 *)list - sBase);
    for (u32 i = 0; i < count; i++) build(in, list[i], read);
}
template <class T> void rawWords(Reader &r, T *FILE_PTR &x, u32 count) { if (T *p = r.raw(x)) words(p, count); }
template <class T> void rawHalves(Reader &r, T *FILE_PTR &x, u32 count) { if (T *p = r.raw(x)) halves(p, count); }
