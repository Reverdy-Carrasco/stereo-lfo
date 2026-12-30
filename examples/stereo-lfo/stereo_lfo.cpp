// stereo lfo: two things more in the unit's own LFOs, in the unit's own way.
//
// TREMOLO. A click of the red knob hands the lower amount to the pan instead of the volume, and back.
// VALUE. DEST goes on past FX FREE to the note and loudspeaker that ELEMENT, RANDOM, MIDI and VELOCITY have, then to the
// same FREE; PARAMETER is then VOLUME, PITCH or PAN.
//
// The sound. Both LFOs work on each voice apart. TE's tremolo multiplies a voice's volume, 128 words, by its wave: this
// pack hands that same function 128 words that say "the middle", and what comes back is where the voice stands between left
// and right, sample by sample. VALUE's oscillator is the firmware's too; its value goes to the voice's volume, pitch or pan
// by the sums ELEMENT does there. A synth's voice has 128 words of pan which the firmware's own mix reads. The drum sampler
// takes the pan with the struck key's settings and glides by itself. dbox and packs' drums have no pan: the drum's sound is
// balanced as a whole, as the last key struck says. AMP: the input is balanced before the amp.
//
// The functions are reached by their words in the LFOs' tables of functions; no code of the firmware is changed. What is
// saved is in the LFO's own eight words, so it goes with the sound, its copies and its presets: TREMOLO's in a word it does
// not use, VALUE's in the DEST word itself, just under its end. Without the pack, TREMOLO is on the volume again and VALUE on
// FX FREE.
//
// The pages are the unit's, their pictures made on the unit from its own with parts of its own. When another pack's picture
// is VALUE's page (fx train's is), the new destination is painted over it instead, in strokes of our own.

#include "build_r6e_card.h"
#include "stereo_lfo_art.h"

typedef unsigned int u32;
typedef unsigned char u8;

extern "C" const Op1fCard op1f_card_stereo_lfo OP1F_NAMED("op1f_card_stereo_lfo");

enum { PLACES = 16, DRUM = 8, WORDS = 8, SAMPLES = 128, FRAMES = 64, KIND_TREMOLO = 0, KIND_VALUE = 1 };
enum { ENGINE_AMP = 14, DRUM_SAMPLER = 9, KEY_PITCH = 0, KEY_PAN = 5 };
enum { OF_VOICE = 0, OF_SYNTH_FX = 2, OF_DRUM = 3, OF_DRUM_FX = 5 };          // what an LFO is asked to move
static const int ONE = 0x7fffffff, MIDDLE = 0x40000000, LEAST = 0x00010000;

#define W(a) (*(volatile u32*)(a))
#define BUILT(host) (W((host) ? 0x84a01528u : 0x84a01524u) & 7u)            // the slot the sound's thread plays
#define SHOWN(host) (W((host) ? 0x11904708u : 0x11904704u) & 7u)            // the slot the page shows
#define KIND_OF(place) W(((place) & 8u ? 0x119035c0u : 0x119035a0u) + ((place) & 7u) * 4u)
#define BLOCK_OF(place) (((place) & 8u ? 0x11903ae0u : 0x119037e0u) + ((place) & 7u) * 32u)
#define ENGINE_OF(place) W(((place) & 8u ? 0x11904734u : 0x11904714u) + ((place) & 7u) * 4u)
#define RECORD_OF(place) (((place) & 8u ? 0x0802377cu : 0x080235dcu) + ((place) & 7u) * 52u)
#define STEPS ((int*)0x11903c04u)                                             // a voice's pitch, 128 words
#define PAN ((int*)0x11903e04u)                                               // its pan, 0x40000000 the middle
#define VOLUME ((int*)0x11904404u)                                            // its volume
#define INPUT ((int*)0x119025a0u)                                             // the input's block, left and right in turn
#define SETTINGS ((int*)0x11904754u)                                          // the struck key's eight settings, for its voice

// ---------------------------------------------------------------- what is kept, in the LFO's own words

// TREMOLO's sixth word: MARK_PAN, the lower amount is the pan. VALUE's DEST: its last value less the detents past it, 1 to
// 12. The firmware reads the destination and FREE in the word's top five bits, the same for all of these. A word is saved by
// its upper half only, and a sound with a DEST over the last value has its LFO refused when it loads. Version 1 kept the
// detents in VALUE's seventh word, where the eg pack has its sustain and release (never over 0x3fff): a mark found there is
// still read, and moved.
enum { TREMOLO_WORD = 5, DEST_WORD = 2, WORD_OF_ONE = 6, MARK_PAN = 0x5350, MARK_OF_ONE = 0x5300, MIX_FREE = 7, MIX_MOST = 12, DEST_LAST = 11264 };
static inline u32 pan_on(const volatile u32* words) { return (words[TREMOLO_WORD] >> 16) == (u32)MARK_PAN; }
static inline u32 mix_of_one(const volatile u32* words) {
    u32 at = (words[WORD_OF_ONE] >> 16) - (u32)MARK_OF_ONE;
    return at <= (u32)MIX_MOST ? at : 0u;
}
// A turn past the end: the firmware turns its own knob too, which lights the box, and stops at its last value. For a few
// frames what the turn asked for is held here, and put back into the word on the display thread.
enum { HOLD_FRAMES = 4 };
static volatile u8 hold_to[PLACES], hold_left[PLACES];
static inline u32 place_of(const volatile u32* words) {                       // PLACES for words that are no sound's own
    u32 synth = (u32)words - BLOCK_OF(0u), drum = (u32)words - BLOCK_OF((u32)DRUM);
    return synth < 256u ? synth >> 5 : drum < 256u ? (u32)DRUM + (drum >> 5) : (u32)PLACES;
}
static inline u32 mix_at(const volatile u32* words) {
    u32 place = place_of(words);
    if (place < (u32)PLACES && hold_left[place]) return hold_to[place];
    u32 at = (u32)DEST_LAST - (words[DEST_WORD] >> 16);
    return at - 1u < (u32)MIX_MOST ? at : mix_of_one(words);
}

// ---------------------------------------------------------------- sums, as the firmware's

#define SUM(name, text) static inline int name(int a, int b) { int r; asm(text : "=d"(r) : "d"(a), "d"(b) : "cc"); return r; }
SUM(times, "%0 = %1 * %2 (T);")
SUM(plus, "%0 = %1 + %2 (S);")
SUM(minus, "%0 = %1 - %2 (S);")
static inline int doubled(int a) { int r; asm("%0 = %1 << 1 (S);" : "=d"(r) : "d"(a) : "cc"); return r; }
static inline int left_of(int pan) { return doubled(minus(ONE, pan)); }       // the firmware's law: the far side falls,
static inline int right_of(int pan) { return doubled(pan); }                  // the near one stays
static inline int size_of(int a) { int r; asm("%0 = ABS %1;" : "=d"(r) : "d"(a) : "cc"); return r; }

// ---------------------------------------------------------------- the LFOs, on the sound's thread

struct Lfo { const void* table; u32 phase; };                                 // the firmware's object
#define STOCK_TREMOLO ((int (*)(Lfo*, const u32*, int))0x8d509db4u)
#define STOCK_VALUE ((int (*)(Lfo*, const u32*, int))0x8d50d4c8u)
#define STOCK_WAVE ((int (*)(u32*, const u32*))0x8d50d3fau)                   // VALUE's next value, times the amount: 16 bits
#define STOCK_STEP ((int (*)(int, int))0x8d504574u)                           // a pitch moved by so many cents
#define STOCK_LEVEL ((int (*)(Lfo*, const u32*, int))0x8d5096dcu)             // a struck key's level
#define FREE_WAVE 0x08026a14u                                                 // the wave all voices share: its phase, and at +8 its value

static Lfo* newest;                                                           // the voice last begun
static volatile int heard_at[2];                                              // where it stood last, for the page
static volatile u32 heard[2];
static int kept[SAMPLES], ramp[SAMPLES], balance[FRAMES];
static volatile u32 balance_ready;

// A voice put where `at` says, 0x40000000 the middle, about where it stands already.
static void placed(Lfo* lfo, u32 host, const int* at) {
    u32 place = host ? DRUM + BUILT(1) : BUILT(0), engine = ENGINE_OF(place), amp = !host && engine == ENGINE_AMP;
    u32 last = amp || newest == lfo || newest == 0;
    if (last) {
        heard_at[host] = at[SAMPLES - 1];
        ++heard[host];
    }
    if (amp) {
        int* in = INPUT;
        for (u32 i = 0; i < FRAMES; ++i) {
            in[2 * i] = times(in[2 * i], left_of(at[2 * i]));
            in[2 * i + 1] = times(in[2 * i + 1], right_of(at[2 * i]));
        }
    } else if (!host) {
        int* pan = PAN;
        for (u32 i = 0; i < SAMPLES; ++i) {
            int to = plus(pan[i], at[i] - MIDDLE);
            pan[i] = to < 0 ? 0 : to;
        }
    } else if (engine == DRUM_SAMPLER) {
        int law = SETTINGS[KEY_PAN] & 1, to = plus(SETTINGS[KEY_PAN] & ~1, at[SAMPLES - 1] - MIDDLE);
        SETTINGS[KEY_PAN] = ((to < 0 ? 0 : to) & ~1) | law;                   // bit 0: the unit's other law, A and B
    } else if (last) {
        for (u32 i = 0; i < FRAMES; ++i) balance[i] = at[2 * i];
        balance_ready = 1;
    }
}

extern "C" int stereo_tremolo(Lfo* lfo, const u32* words, int of) OP1F_NAMED("stereo_tremolo");
extern "C" int stereo_tremolo(Lfo* lfo, const u32* words, int of) {
    if ((of != OF_VOICE && of != OF_DRUM) || !pan_on(words)) return STOCK_TREMOLO(lfo, words, of);
    if (lfo->phase == 0) newest = lfo;                                        // a note's beginning sets it to 0
    int* v = VOLUME;
    for (u32 i = 0; i < SAMPLES; ++i) { kept[i] = v[i]; v[i] = MIDDLE; }
    int moved = STOCK_TREMOLO(lfo, words, of);                                // the pitch as ever; the wave on the middle
    placed(lfo, of == OF_DRUM, v);
    for (u32 i = 0; i < SAMPLES; ++i) v[i] = kept[i];
    return moved;
}

// Each voice's last value, so that a block goes on from the one before.
enum { VOICES = 16 };
static struct { Lfo* lfo; int value; } before[VOICES];
static u32 before_next;

static int gone_on(Lfo* lfo, int value) {
    for (u32 i = 0; i < VOICES; ++i)
        if (before[i].lfo == lfo) { int was = before[i].value; before[i].value = value; return was; }
    u32 i = before_next++ & (VOICES - 1u);
    before[i].lfo = lfo;
    before[i].value = value;
    return value;
}

enum { TO_VOLUME = 0, TO_PITCH = 1, TO_PAN = 2 };
static Lfo* level_for;                                                        // the drum voice whose level VALUE moves
static int level_by;

extern "C" int stereo_value(Lfo* lfo, const u32* words, int of) OP1F_NAMED("stereo_value");
extern "C" int stereo_value(Lfo* lfo, const u32* words, int of) {
    u32 mix = mix_at(words);
    if (mix == 0) return STOCK_VALUE(lfo, words, of);
    if (of == OF_SYNTH_FX || of == OF_DRUM_FX) {                              // the shared wave goes on, as in the firmware
        *(volatile short*)(FREE_WAVE + 8u) = (short)STOCK_WAVE((u32*)FREE_WAVE, words);
        return 0;
    }
    if (of != OF_VOICE && of != OF_DRUM) return 0;
    if (lfo->phase == 0 || mix >= (u32)MIX_FREE) newest = lfo;
    int now = mix >= (u32)MIX_FREE ? *(volatile short*)(FREE_WAVE + 8u) : (short)STOCK_WAVE(&lfo->phase, words);
    now = (int)((u32)now << 16);
    u32 to = words[3] >> 28, host = of == OF_DRUM;
    if (to == (u32)TO_PITCH) now = times(now, size_of((int)words[1]));        // finer near the middle, as ELEMENT's
    int was = gone_on(lfo, now), by = (now >> 7) - (was >> 7);
    if (to == (u32)TO_PAN) {
        int at = plus(MIDDLE, was >> 1);
        by >>= 1;
        for (u32 i = 0; i < SAMPLES; ++i) { at = plus(at, by); ramp[i] = at < 0 ? 0 : at; }
        placed(lfo, host, ramp);
    } else if (to == (u32)TO_PITCH) {                                         // two octaves either way
        if (host) {
            SETTINGS[KEY_PITCH] = plus(SETTINGS[KEY_PITCH], times(now, 0x30000000));
        } else {
            int* step = STEPS;
            int from = STOCK_STEP(step[0], ((was >> 12) * 2400) >> 19), end = STOCK_STEP(step[0], ((now >> 12) * 2400) >> 19);
            by = (end - from) >> 7;
            for (u32 i = 0; i < SAMPLES; ++i) step[i] = from += by;
        }
    } else if (to == (u32)TO_VOLUME) {
        if (host) {
            level_for = lfo;
            level_by = now;
        } else {
            int* v = VOLUME;
            for (u32 i = 0; i < SAMPLES; ++i) {
                was = plus(was, by);
                int x = plus(v[i], times(v[i], was));
                v[i] = x < LEAST ? LEAST : x;
            }
        }
    }
    return 1;
}

// The level a struck key plays at, asked by the drum right after the LFO: 16 bits.
extern "C" int stereo_level(Lfo* lfo, const u32* words, int velocity) OP1F_NAMED("stereo_level");
extern "C" int stereo_level(Lfo* lfo, const u32* words, int velocity) {
    int level = STOCK_LEVEL(lfo, words, velocity);
    if (level_for != lfo) return level;
    level_for = 0;
    int x = (int)((u32)level << 16);
    x = plus(x, times(x, level_by)) >> 16;
    return x < 1 ? 1 : x;
}

// The drum's sound, when its voices have no pan of their own.
extern "C" void stereo_stage(const Op1fBlock* now) OP1F_NAMED("stereo_stage");
extern "C" void stereo_stage(const Op1fBlock* now) {
    if (!balance_ready || now->host != 1u) return;
    balance_ready = 0;
    int *l = now->left, *r = now->right;
    for (u32 i = 0; i < FRAMES; ++i) {
        l[i] = times(l[i], left_of(balance[i]));
        r[i] = times(r[i], right_of(balance[i]));
    }
}

// ---------------------------------------------------------------- the knobs, on the key thread

enum { PAGE_TREMOLO = 31, PAGE_VALUE = 32, MODE_DRUM = 1, OCHRE = 1, GREY = 2, RED_CLICK = 57 };
static volatile u32 dirty;                                                    // a bit a place whose words go into its document
static volatile u32 value_ready;                                              // VALUE's page has our parts

extern "C" int stereo_input(const Op1fInput* e) OP1F_NAMED("stereo_input");
extern "C" int stereo_input(const Op1fInput* e) {
    if (e->mode > (u32)MODE_DRUM || (e->screen != (u32)PAGE_TREMOLO && e->screen != (u32)PAGE_VALUE)) return 0;
    u32 place = e->mode == (u32)MODE_DRUM ? DRUM + SHOWN(1) : SHOWN(0), kind = KIND_OF(place);
    volatile u32* words = (volatile u32*)BLOCK_OF(place);
    if (e->screen == (u32)PAGE_TREMOLO && kind == (u32)KIND_TREMOLO) {
        if (e->what == (u32)OP1F_TURN) return e->shift && e->key == (u32)OCHRE;   // the word the mark is in
        if (e->what != (u32)OP1F_DOWN || e->key != (u32)RED_CLICK) return 0;
        words[TREMOLO_WORD] = pan_on(words) ? 0u : (u32)MARK_PAN << 16;
        dirty |= 1u << place;
        return 1;
    }
    if (e->screen == (u32)PAGE_VALUE && kind == (u32)KIND_VALUE && e->what == (u32)OP1F_TURN && e->key == (u32)GREY) {
        if (e->shift) return 1;
        int at = (int)mix_at(words), to = at, by = e->turn >= 0 ? (e->turn + 1023) >> 10 : -((1023 - e->turn) >> 10);   // detents
        if (by > 0 && (at || (value_ready && (words[DEST_WORD] >> 16) == (u32)DEST_LAST))) to = at + by;
        else if (by < 0 && at) to = at + by;
        to = to < 0 ? 0 : to > MIX_MOST ? MIX_MOST : to;
        if (at || to) {
            hold_to[place] = (u8)to;
            hold_left[place] = (u8)HOLD_FRAMES;
        }
    }
    return 0;
}

// ---------------------------------------------------------------- the pages, on the display thread

#define WORDS_DOC(record, words) ((void (*)(u32, const u32*))0x8d4f3c84u)((record), (words))
#define SCREENS ((void** (*)())0x8fc261fcu)
#define FIND_NODE ((void* (*)(void*, const char*, int))0x8fc25cc0u)
#define LABEL_OF ((void* (*)(void*, void*, int))0x8fc25abcu)
#define LABEL_TEXT ((void (*)(void*, const char*, int))0x8fc3aa3cu)
enum { MID_X = 400 * 1024, MID_Y = 161434 };                                  // the box's middle, in 1024ths of a pixel

static struct {
    u32 asked, up, seen, still;
    void *one, *two, *side[2], *arc[2];
    int size[2];
} tremolo;
static struct {
    u32 asked, up, name;
    void *dest, *mix, *mix_free, *param, *label;
    u32 painted;                                                              // another pack's picture: ours is painted over it
} value;

static void* screen_of(u32 page) {                                            // 0 until its picture is read
    void** screens = SCREENS();
    void* screen = screens ? screens[page] : 0;
    return screen && ((u32*)screen)[1] ? screen : 0;
}

static u32 parts(void* screen, const char* const* name, void** const* part, u32 count) {
    u32 found = 0;
    for (u32 i = 0; i < count; ++i) if ((*part[i] = FIND_NODE(screen, name[i], 1)) != 0) ++found;
    return found == count;
}

// One loudspeaker, `size` 1024 for the unit's own; the left one is the right one turned by half, about the box's middle: it
// is the same above and below.
static void speaker(u32 side, int size) {
    if (tremolo.size[side] == size) return;
    tremolo.size[side] = size;
    int to = side ? size : -size;
    int m[9] = { to, 0, 0, 0, to, 0, MID_X + (side ? 1024 : -1024) - 378 * to, MID_Y - (MID_Y >> 4) * to / 64, 1024 };
    op1f_move(tremolo.side[side], m);
}

static void tremolo_page(u32 host, u32 place) {
    if (!tremolo.asked) {
        void* screen = screen_of(PAGE_TREMOLO);
        if (screen == 0) return;
        tremolo.asked = 1;
        static const char* const NAME[6] = { "sto", "stp", "stl", "str", "stm", "stq" };
        static void** const PART[6] = { &tremolo.one, &tremolo.two, &tremolo.side[0], &tremolo.side[1], &tremolo.arc[0], &tremolo.arc[1] };
        if (!parts(screen, NAME, PART, 6)) tremolo.two = 0;
        if (tremolo.two) op1f_show(tremolo.two, 0);
    }
    if (tremolo.two == 0) return;
    u32 on = KIND_OF(place) == (u32)KIND_TREMOLO && pan_on((const volatile u32*)BLOCK_OF(place));
    if (tremolo.up != on) {
        tremolo.up = on;
        op1f_show(tremolo.one, !on);
        op1f_show(tremolo.two, (int)on);
    }
    if (!on) return;
    u32 count = heard[host];
    tremolo.still = count == tremolo.seen ? tremolo.still + 1u : 0u;
    tremolo.seen = count;
    int at = tremolo.still < 4u ? heard_at[host] : MIDDLE;                    // nothing plays: both the same
    for (u32 side = 0; side < 2u; ++side) {
        int level = (side ? right_of(at) : left_of(at)) >> 21;                // 0 to 1023
        op1f_show(tremolo.arc[side], level > 340);
        speaker(side, 560 + ((level * 240) >> 10));
    }
}

static void value_page_found() {
    void* screen = value.asked ? 0 : screen_of(PAGE_VALUE);
    if (screen == 0) return;
    value.asked = 1;
    void* node;
    static const char* const NAME[5] = { "sto", "stm", "stf", "stp", "stn" };
    void** const PART[5] = { &value.dest, &value.mix, &value.mix_free, &value.param, &node };
    u32 all = parts(screen, NAME, PART, 5);
    if (value.mix) op1f_show(value.mix, 0);
    if (value.mix_free) op1f_show(value.mix_free, 0);
    if (!all) { value.dest = 0; value.painted = 1; return; }
    value.label = LABEL_OF(screen, node, OP1F_CENTRE);
    LABEL_TEXT(value.label, "", 0);
    value.name = 9;
    value_ready = 1;
}

// Over another pack's picture. The DEST box's colour is read from the frame, since it lights when it is turned: four places
// of the box that no icon reaches say the same grey, and the ground beside it is black. When they do not (a notice lies
// over the page, or that picture is not laid out as the unit's) nothing is painted, and DEST ends at FX FREE.
enum { BOX_LEFT = 256, BOX_TOP = 78, BOX_WIDE = 51, BOX_TALL = 51, ICON_X = 261, ICON_Y = 89, FREE_UP = 9, NAME_X = 349, NAME_Y = 51 };
static void value_painted(void* canvas, u32 place) {
    static const short AT[5][2] = { { BOX_LEFT, BOX_TOP }, { BOX_LEFT + BOX_WIDE - 1, BOX_TOP }, { BOX_LEFT, BOX_TOP + BOX_TALL - 1 },
                                    { BOX_LEFT + BOX_WIDE - 1, BOX_TOP + BOX_TALL - 1 }, { 240, 80 } };
    unsigned short see[5] = { 0, 1, 2, 3, 4 };
    for (u32 i = 0; i < 5u; ++i) op1f_paint_copy(canvas, AT[i][0], AT[i][1], 1, 1, &see[i], 1);
    u32 green = (see[0] >> 5) & 63u;
    u32 clear = see[0] == see[1] && see[0] == see[2] && see[0] == see[3] && see[4] == 0 && green >= 13u && green <= 28u;
    value_ready = clear;
    u32 mix = KIND_OF(place) == (u32)KIND_VALUE ? mix_at((volatile u32*)BLOCK_OF(place)) : 0u;
    if (!clear || mix == 0) return;
    u32 free = mix >= (u32)MIX_FREE, name = (((volatile u32*)BLOCK_OF(place))[3] >> 28) & 3u;
    op1f_paint_box(canvas, BOX_LEFT, BOX_TOP, BOX_WIDE, free ? 31 : BOX_TALL, see[0]);   // the FREE below stays
    op1f_paint_mask(canvas, ICON_X, ICON_Y - (free ? FREE_UP : 0), ICON_WIDE, ICON_TALL, ICON_COVER[0], ICON_WIDE, OP1F_COLOUR(205, 208, 194));
    op1f_paint_box(canvas, 246, 134, 72, 14, 0);                              // fx train's wagon under the box: no effect is moved
    op1f_paint_box(canvas, 326, NAME_Y, 106, 13, 0);
    if (name < 3u) op1f_paint_mask(canvas, NAME_X, NAME_Y, NAME_WIDE, NAME_TALL, NAME_COVER[name], NAME_WIDE, OP1F_COLOUR(229, 40, 23));
    else op1f_paint_box(canvas, 376, 56, 6, 2, OP1F_COLOUR(229, 40, 23));
}

static void value_page(u32 place) {
    if (value.dest == 0) return;
    volatile u32* words = (volatile u32*)BLOCK_OF(place);
    u32 mix = KIND_OF(place) == (u32)KIND_VALUE ? mix_at(words) : 0u;
    u32 up = mix == 0 ? 0u : mix < (u32)MIX_FREE ? 1u : 2u;
    if (value.up != up) {
        value.up = up;
        op1f_show(value.dest, up == 0);
        op1f_show(value.param, up == 0);
        op1f_show(value.mix, up == 1u);
        op1f_show(value.mix_free, up == 2u);
    }
    u32 name = up ? (words[3] >> 28) & 3u : 9u;
    if (value.name != name) {
        static const char* const SAYS[4] = { "volume", "pitch", "pan", "-" };
        value.name = name;
        LABEL_TEXT(value.label, up ? SAYS[name] : "", 200);
    }
}

// A sound of version 1's: its mark goes from the seventh word to DEST, once.
static void bring_over() {
    for (u32 p = 0; p < PLACES; ++p) {
        volatile u32* words = (volatile u32*)BLOCK_OF(p);
        u32 mix = KIND_OF(p) == (u32)KIND_VALUE ? mix_of_one(words) : 0u;
        if (mix == 0) continue;
        words[DEST_WORD] = ((u32)DEST_LAST - mix) << 16;
        words[WORD_OF_ONE] = 0;
        u32 mask = op1f_mask();
        dirty |= 1u << p;
        op1f_unmask(mask);
    }
}

extern "C" void stereo_frame(const Op1fFrame* now) OP1F_NAMED("stereo_frame");
extern "C" void stereo_frame(const Op1fFrame* now) {
    value_page_found();
    bring_over();
    for (u32 p = 0; p < PLACES; ++p) {
        if (hold_left[p] == 0) continue;
        u32 word = ((u32)DEST_LAST - hold_to[p]) << 16;
        volatile u32* words = (volatile u32*)BLOCK_OF(p);
        u32 mask = op1f_mask();
        if (KIND_OF(p) == (u32)KIND_VALUE && words[DEST_WORD] != word) {
            words[DEST_WORD] = word;
            dirty |= 1u << p;
        }
        --hold_left[p];
        op1f_unmask(mask);
    }
    u32 host = now->mode == (u32)MODE_DRUM, place = host ? DRUM + SHOWN(1) : SHOWN(0);
    if (now->screen == (u32)PAGE_TREMOLO) tremolo_page(host, place);
    if (now->screen == (u32)PAGE_VALUE) value_page(place);
    if (now->screen == (u32)PAGE_VALUE && value.painted && now->page == 0 && now->canvas) value_painted(now->canvas, place);
    u32 todo = dirty;
    if (todo == 0) return;
    for (u32 p = 0; p < PLACES; ++p) {
        if (((todo >> p) & 1u) == 0) continue;
        u32 mask = op1f_mask();
        dirty &= ~(1u << p);
        op1f_unmask(mask);
        u32 words[WORDS];
        for (u32 i = 0; i < WORDS; ++i) words[i] = W(BLOCK_OF(p) + 4u * i);
        WORDS_DOC(RECORD_OF(p), words);
    }
}
