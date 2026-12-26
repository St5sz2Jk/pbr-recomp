// The files of the sound library (libs/nw4r/src/snd) in the PC's byte order. The library's readers call these before they
// look at a file. A tag of four letters says whether that happened already: the PC reads it as one number, so it is
// turned around as well. The sound data stay as they are; the mixer in sound_chip.cpp reads them.
#include "file_reader.hpp"
#include "pc/sound_data.hpp"
#include <nw4r/snd.h>
using namespace nw4r;
using namespace nw4r::snd;
using namespace nw4r::snd::detail;

static bool begin(const void *file, const char *tag, u32 size) { // size 0: as the file header says
    if (memcmp(file, tag, 4)) return false;
    startFile(const_cast<void *>(file), size ? size : __builtin_bswap32(((const u32 *)file)[2]));
    return true;
}
template <class T> static T *at(T *, void *base, u32 offset) { return (T *)((u8 *)base + offset); }
#define AT(type, base, offset) at((type *)0, base, offset)
static bool first(const void *p) { u32 o = (const u8 *)p - sBase; return o < sSize && firstVisit(o); }
// An offset with its kind. NULL: there is nothing
template <class R> static void *ref(R &r, void *base) { sw(&r.value, 4); return r.value && r.refType == Util::REFTYPE_OFFSET ? (u8 *)base + r.value : NULL; }
static void header(void *file, u32 offsets) { // the common header, then offsets and sizes of the blocks
    ut::BinaryFileHeader *h = (ut::BinaryFileHeader *)file;
    words(&h->signature, 1); halves(&h->byteOrder, 2); words(&h->fileSize, 1); halves(&h->headerSize, 2); words(h + 1, offsets);
}
static void wave(WaveFile::WaveInfo *w) {
    if (!first(&w->sampleRate)) return;
    halves(&w->sampleRate, 1); words(&w->loopStart, 5);
    u32 *channels = AT(u32, w, w->channelInfoTableOffset);
    words(channels, w->numChannels);
    for (u32 i = 0; i < w->numChannels; i++) {
        WaveFile::WaveChannelInfo *c = AT(WaveFile::WaveChannelInfo, w, channels[i]);
        words(c, sizeof(*c) / 4);
        if (c->adpcmOffset) halves(AT(u16, w, c->adpcmOffset), sizeof(AdpcmInfo) / 2);
    }
}

static void region(BankFile::DataRegion *r, void *base, bool tune) {
    if (!first(&r->value)) return;
    void *p = ref(*r, base);
    if (!p) return;
    switch (r->dataType) {
        case 1: { BankFile::InstParam *i = (BankFile::InstParam *)p; words(&i->waveIndex, 1); if (tune) words(&i->tune, 1); } break;
        case 2: { u32 n = *(u8 *)p; for (u32 i = 0; i < n; i++) region(AT(BankFile::DataRegion, p, (n + 4) / 4 * 4) + i, base, tune); } break;
        case 3: { BankFile::IndexTable *t = (BankFile::IndexTable *)p; for (int i = 0; i <= t->max - t->min; i++) region((BankFile::DataRegion *)t->ref + i, base, tune); } break;
    }
}
void pbr_convertBank(const void *file) {
    if (!begin(file, "RBNK", 0)) return;
    BankFile::Header *h = (BankFile::Header *)file;
    header(h, 4);
    BankFile::DataBlock *d = AT(BankFile::DataBlock, h, h->dataBlockOffset);
    words(d, 3);
    for (u32 i = 0; i < d->instTable.count; i++) region(&d->instTable.items[i], &d->instTable, h->fileHeader.version >= NW4R_VERSION(1, 1));
    if (h->waveBlockOffset) {
        BankFile::WaveBlock *w = AT(BankFile::WaveBlock, h, h->waveBlockOffset);
        words(w, 3);
        for (u32 i = 0; i < w->waveInfoTable.count; i++) if (void *p = ref(w->waveInfoTable.items[i], &w->waveInfoTable)) wave((WaveFile::WaveInfo *)p);
    }
    endFile(0, 'RBNK');
}
void pbr_convertWaveSounds(const void *file) {
    if (!begin(file, "RWSD", 0)) return;
    WsdFile::Header *h = (WsdFile::Header *)file;
    header(h, 4);
    bool pitch = h->fileHeader.version >= NW4R_VERSION(1, 1);
    WsdFile::DataBlock *d = AT(WsdFile::DataBlock, h, h->dataBlockOffset);
    words(d, 3);
    void *base = &d->wsdCount;
    for (u32 i = 0; i < d->wsdCount; i++) {
        WsdFile::Wsd *s = (WsdFile::Wsd *)ref(d->refWsd[i], base);
        if (!s) continue;
        WsdFile::WsdInfo *info = (WsdFile::WsdInfo *)ref(s->refWsdInfo, base);
        if (info && pitch) words(&info->pitch, 1);
        ref(s->refTrackTable, base); // the library does not read it
        WsdFile::NoteTable *notes = (WsdFile::NoteTable *)ref(s->refNoteTable, base);
        if (!notes) continue;
        words(&notes->count, 1);
        for (u32 k = 0; k < notes->count; k++)
            if (WsdFile::NoteInfo *n = (WsdFile::NoteInfo *)ref(notes->items[k], base)) { words(&n->waveIndex, 1); halves(&n->hold, 1); if (pitch) words(&n->pitch, 1); }
    }
    if (h->waveBlockOffset) {
        WsdFile::WaveBlock *w = AT(WsdFile::WaveBlock, h, h->waveBlockOffset);
        words(w, 2);
        if (!pitch) OSPanic(__FILE__, __LINE__, "RWSD of version 1.0"); // its wave table has no count
        words(&w->waveCount, 1); words(w->offsetTable, w->waveCount);
        for (u32 i = 0; i < w->waveCount; i++) wave(AT(WaveFile::WaveInfo, w, w->offsetTable[i]));
    }
    endFile(0, 'RWSD');
}
void pbr_convertSoundSequence(const void *file) { // the sequence itself is a row of bytes
    if (!begin(file, "RSEQ", 0)) return;
    SeqFile::Header *h = (SeqFile::Header *)file;
    header(h, 4); words(AT(u32, h, h->dataBlockOffset), 3);
    endFile(0, 'RSEQ');
}
void pbr_convertStreamHeader(const void *file) {
    if (begin(file, "RSTM", sizeof(StrmFile::Header))) header(const_cast<void *>(file), 6);
}
void pbr_convertStream(const void *file) {
    pbr_convertStreamHeader(file);
    StrmFile::Header *h = (StrmFile::Header *)file;
    StrmFile::HeadBlock *b = AT(StrmFile::HeadBlock, h, h->headBlockOffset);
    if (!begin(b, "HEAD", h->headBlockSize)) return;
    words(b, 2);
    void *base = &b->refDataHeader;
    StrmFile::StrmDataInfo *info = (StrmFile::StrmDataInfo *)ref(b->refDataHeader, base);
    halves(&info->sampleRate, 2); words(&info->loopStart, 11);
    if (StrmFile::TrackTable *t = (StrmFile::TrackTable *)ref(b->refTrackTable, base)) for (u32 i = 0; i < t->trackCount; i++) ref(t->refTrackHeader[i], base);
    StrmFile::ChannelTable *t = (StrmFile::ChannelTable *)ref(b->refChannelTable, base);
    for (u32 i = 0; i < t->channelCount; i++)
        if (StrmFile::ChannelInfo *c = (StrmFile::ChannelInfo *)ref(t->refChannelHeader[i], base))
            if (void *a = ref(c->refAdpcmInfo, base)) halves(a, sizeof(AdpcmInfo) / 2);
    endFile(0, 'RSTM');
}
void pbr_convertStreamHistory(u16 *s, u32 count) { while (count--) { *s = __builtin_bswap16(*s); s++; } }

void pbr_convertArchiveHeader(const void *file) {
    if (begin(file, "RSAR", sizeof(SoundArchiveFile::Header))) header(const_cast<void *>(file), 6);
}
void pbr_convertArchiveNames(const void *block, u32 size) {
    if (!begin(block, "SYMB", size)) return;
    SoundArchiveFile::SymbolBlock *b = (SoundArchiveFile::SymbolBlock *)block;
    words(b, 7);
    u32 *offsets = (u32 *)&b->stringBlock;
    u32 *names = AT(u32, offsets, offsets[0]);
    words(names, 1); words(names + 1, names[0]);
    for (u32 i = 1; i < 5; i++) {
        if (!offsets[i]) continue;
        SoundArchiveFile::StringTree *t = AT(SoundArchiveFile::StringTree, offsets, offsets[i]);
        words(t, 2);
        for (u32 k = 0; k < t->nodeTable.count; k++) { SoundArchiveFile::StringTreeNode *n = &t->nodeTable.items[k]; halves(n, 2); words(&n->leftIdx, 4); }
    }
    endFile(0, 'SYMB');
}
// The entries of one table of the archive
#define EACH(type, table, name) \
    if (Util::Table<Util::DataRef<type> > *t = (Util::Table<Util::DataRef<type> > *)(table)) \
        for (u32 i = (words(&t->count, 1), 0); i < t->count; i++) if (type *name = (type *)ref(t->items[i], base))
void pbr_convertArchiveInfo(const void *block, u32 size) {
    if (!begin(block, "INFO", size)) return;
    using namespace SoundArchiveFile;
    InfoBlock *b = (InfoBlock *)block;
    words(b, 2);
    Info *base = &b->info;
    EACH(SoundCommonInfo, ref(base->soundTableRef, base), s) {
        words(&s->stringId, 3); words(s->userParam, 2);
        if (Sound3DParam *p = (Sound3DParam *)ref(s->param3dRef, base)) words(&p->flags, 1);
        void *p = ref(s->soundInfoRef, base);
        if (p && s->soundInfoRef.dataType == 1) words(p, 3);
        if (p && s->soundInfoRef.dataType == 3) words(p, 2);
    }
    EACH(SoundArchiveFile::BankInfo, ref(base->bankTableRef, base), k) words(k, 2);
    EACH(SoundArchiveFile::PlayerInfo, ref(base->playerTableRef, base), p) { words(&p->stringId, 1); words(&p->heapSize, 1); }
    EACH(SoundArchiveFile::FileInfo, ref(base->fileTableRef, base), f) {
        words(f, 3); ref(f->extFilePathRef, base);
        void *places = ref(f->filePosTableRef, base);
        EACH(SoundArchive::FilePos, places, p) words(p, 2);
    }
    EACH(SoundArchiveFile::GroupInfo, ref(base->groupTableRef, base), g) {
        words(&g->stringId, 2); ref(g->extFilePathRef, base); words(&g->offset, 4);
        void *items = ref(g->itemTableRef, base);
        EACH(SoundArchiveFile::GroupItemInfo, items, m) words(m, 5);
    }
    if (void *p = ref(base->soundArchivePlayerInfoRef, base)) halves(p, 7);
    endFile(0, 'INFO');
}

// For tests/convert.py: whatever it is
bool pbr_convertSound(const void *f, u32 size) {
    const char *tag = (const char *)f;
    if (!memcmp(tag, "RBNK", 4)) pbr_convertBank(f);
    else if (!memcmp(tag, "RWSD", 4)) pbr_convertWaveSounds(f);
    else if (!memcmp(tag, "RSEQ", 4)) pbr_convertSoundSequence(f);
    else if (!memcmp(tag, "RSTM", 4)) pbr_convertStream(f);
    else if (!memcmp(tag, "SYMB", 4)) pbr_convertArchiveNames(f, size);
    else if (!memcmp(tag, "INFO", 4)) pbr_convertArchiveInfo(f, size);
    else return false;
    return true;
}
