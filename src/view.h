#ifndef MOMENTARY_FX_VIEW_H
#define MOMENTARY_FX_VIEW_H

#include <resona/ui.h>
#include "../algorithms/unusual-fxs-dsp/src/parameters.h"
#include "../algorithms/unusual-fxs-dsp/src/rhythm.h"

namespace momentary_fx {

struct ViewRow { const char *label; const char *value; };
enum class Page { Effect, Menu, MidiMenu, Midi, Tuner, Chain, ConfirmReset };

struct View {
    Page page;
    int mode;
    int menu_accent_mode; // 0..kEffectCount-1 for effect accent, -1 for tuner/white
    bool active;
    bool locked;
    bool ready;
    bool multi_fx_mode;
    bool input_peak;
    int selected;
    int first;
    int count;
    int total;
    ViewRow rows[8];
    const char *message;
    int bend_progress;
    int retro_progress;
    int tape_progress;
    const char *bend_value;
    int slice_pattern;
    int slice_step;
    uint8_t active_mask;
    uint8_t other_active_mask;
    const char *tuner_reference;
};

constexpr const char *kChainVerticalLabels[kEffectCount] = {
    "FEEDBK",
    "PITCH",
    "FSHIFT",
    "GLITCH",
    "SLICER",
    "RETRO",
    "TSTOP",
};

inline void view_rect(const resona_ui *u, int x, int y, int w, int h, uint16_t c) {
    u->rect(u->ctx, x, y, w, h, c);
}

// Blend fg toward bg in RGB565 (fg_pct in 0..100). Used to dim UI tones while key-locked.
inline uint16_t blend_rgb565(uint16_t fg, uint16_t bg, int fg_pct) {
    const int bg_pct = 100 - fg_pct;
    const int r = (((fg >> 11) & 0x1F) * fg_pct + ((bg >> 11) & 0x1F) * bg_pct + 50) / 100;
    const int g = (((fg >> 5)  & 0x3F) * fg_pct + ((bg >> 5)  & 0x3F) * bg_pct + 50) / 100;
    const int b = (( fg        & 0x1F) * fg_pct + ( bg        & 0x1F) * bg_pct + 50) / 100;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// The Box font advances six pixels per character at scale one.
inline void view_text(const resona_ui *u, int x, int y, int scale, uint16_t c,
                      const char *s, int max_chars) {
    if (!s) return;
    char buf[64];
    int n = 0;
    while (n < max_chars && n < 63 && s[n]) { buf[n] = s[n]; ++n; }
    buf[n] = 0;
    u->text(u->ctx, x, y, scale, c, buf);
}

inline void draw_locked_badge(const resona_ui *u, int x, int y, uint16_t dark, uint16_t white) {
    view_rect(u, x - 3, y - 2, 42, 11, white);
    view_text(u, x, y, 1, dark, "LOCKED", 6);
}

inline void draw_input_peak_footer(const resona_ui *u) {
    const uint16_t red = RESONA_RGB(220, 48, 48);
    const uint16_t white = RESONA_RGB(244, 246, 240);
    const char *msg = "! INPUT PEAK !  LOWER INPUT LEVEL";
    view_rect(u, 0, 148, 320, 24, red);
    const int x = (320 - resona_ui_text_width(1, msg)) / 2;
    view_text(u, x, 156, 1, white, msg, 40);
}

inline void view_upper(const char *src, char *dst, int cap) {
    int i = 0;
    while (src && src[i] && i + 1 < cap) {
        char c = src[i];
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        dst[i++] = c;
    }
    dst[i] = 0;
}

// Keep each text run readable where the pitch fill crosses its bounds.
inline void pitch_text(const resona_ui *u, int fill, int x, int y, int scale,
                       uint16_t on, uint16_t off, uint16_t red, uint16_t dark,
                       const char *s, int limit) {
    if (!s) return;
    int n = 0;
    while (n < limit && n < 63 && s[n]) ++n;
    const int width = n * 6 * scale;
    const bool over = x + width <= fill;
    const bool crosses = x < fill && x + width > fill;
    if (crosses) {
        const bool left = fill - x >= width / 2;
        view_rect(u, x, y, width, 8 * scale, left ? red : dark);
        view_text(u, x, y, scale, left ? on : off, s, limit);
    } else {
        view_text(u, x, y, scale, over ? on : off, s, limit);
    }
}

inline void draw_other_active_bars(const resona_ui *u, uint8_t mask, bool locked,
                                   bool dark_backing, uint16_t dark) {
    if (!mask) return;
    int count = 0;
    for (int i = 0; i < kEffectCount; ++i) {
        if (mask & (1u << i)) ++count;
    }
    if (!count) return;
    const int y = locked ? 20 : 12;
    const int h = locked ? 10 : 12;
    const int total_w = count * 4 + (count - 1) * 2;
    const int x0 = 250 - total_w;
    if (dark_backing) {
        view_rect(u, x0 - 2, y - 1, total_w + 4, h + 2, dark);
    }
    int x = x0;
    for (int i = 0; i < kEffectCount; ++i) {
        if (!(mask & (1u << i))) continue;
        view_rect(u, x, y, 4, h, rgb565(kEffects[i].color));
        x += 6;
    }
}

inline void draw_scroll_arrow(const resona_ui *u, int x, int y, bool up, uint16_t c) {
    // Crisp 7x4 pixel triangle pointing up or down (independent of bitmap font glyphs).
    if (up) {
        view_rect(u, x + 3, y,     1, 1, c);
        view_rect(u, x + 2, y + 1, 3, 1, c);
        view_rect(u, x + 1, y + 2, 5, 1, c);
        view_rect(u, x,     y + 3, 7, 1, c);
    } else {
        view_rect(u, x,     y,     7, 1, c);
        view_rect(u, x + 1, y + 1, 5, 1, c);
        view_rect(u, x + 2, y + 2, 3, 1, c);
        view_rect(u, x + 3, y + 3, 1, 1, c);
    }
}

inline uint16_t effect_accent(int mode) {
    if (mode >= 0 && mode < kEffectCount) return rgb565(kEffects[mode].color);
    return rgb565(kTunerColor);
}

inline void draw_chain_view(resona_ui *u, const View &v, const char *upper_name) {
    const uint16_t dark = RESONA_RGB(16, 22, 30);
    const uint16_t slot_bg = RESONA_RGB(26, 35, 47);
    const uint16_t white = RESONA_RGB(244, 246, 240);
    const uint16_t muted = RESONA_RGB(151, 166, 177);
    const uint16_t accent = effect_accent(v.mode);
    const uint16_t hdr_white = v.locked ? blend_rgb565(white, dark, 45) : white;
    const uint16_t hdr_muted = v.locked ? blend_rgb565(muted, dark, 45) : muted;
    const uint16_t hdr_accent = v.locked ? blend_rgb565(accent, dark, 45) : accent;
    const uint16_t frame_c = v.locked ? blend_rgb565(white, dark, 45) : white;

    view_rect(u, 0, 0, 320, 172, dark);
    view_rect(u, 0, 0, 320, 3, hdr_accent);
    view_text(u, 8, 7, 1, hdr_white, "CHAIN", 5);
    view_text(u, 46, 7, 1, hdr_muted, "OUT <- IN", 9);
    if (v.locked) draw_locked_badge(u, 114, 7, dark, white);
    if (!v.ready) {
        view_text(u, 290, 7, 1, hdr_muted, "DSP", 3);
    } else if (upper_name && upper_name[0]) {
        const int x = 312 - resona_ui_text_width(1, upper_name);
        view_text(u, x, 7, 1, hdr_accent, upper_name, 16);
    }

    // 7 vertical columns in pedalboard right-to-left order:
    // col 0 (leftmost) = Effect 6 (Tape Stop) ... col 6 (rightmost) = Effect 0 (Feedbacker).
    constexpr int kColY = 20;
    constexpr int kColH = 123;
    constexpr int kColW = 43;
    constexpr int kColStep = 45;
    constexpr int kColX0 = 3;

    for (int col = 0; col < kEffectCount; ++col) {
        const int id = (kEffectCount - 1) - col;
        const int cx = kColX0 + col * kColStep;
        const uint16_t col_accent = rgb565(kEffects[id].color);
        const bool is_fill_col = (id == kEffectPitch || id == kEffectRetrorizer || id == kEffectTapeStop);
        const bool is_on = (v.active_mask & (1u << id)) != 0;
        const bool is_sel = (id == v.mode);
        const int raw_prog = id == kEffectPitch ? v.bend_progress :
                             id == kEffectRetrorizer ? v.retro_progress : v.tape_progress;
        const int progress = raw_prog < 0 ? 0 : raw_prog > 1000 ? 1000 : raw_prog;
        const int fill_h = is_fill_col ? (progress * kColH / 1000) : 0;
        const int fill_y = kColY + kColH - fill_h;

        if (is_fill_col) {
            view_rect(u, cx, kColY, kColW, kColH, slot_bg);
            view_rect(u, cx, kColY, kColW, 5, col_accent);
            view_rect(u, cx, kColY + kColH - 2, kColW, 2, hdr_muted);
            if (fill_h > 0) view_rect(u, cx, fill_y, kColW, fill_h, col_accent);
        } else if (is_on) {
            view_rect(u, cx, kColY, kColW, kColH, col_accent);
        } else {
            view_rect(u, cx, kColY, kColW, kColH, slot_bg);
            view_rect(u, cx, kColY, kColW, 5, col_accent);
            view_rect(u, cx, kColY + kColH - 2, kColW, 2, hdr_muted);
        }

        // Render effect label vertically, one bold scale-2 glyph per row.
        const char *label = kChainVerticalLabels[id];
        int len = 0;
        while (label[len]) ++len;
        constexpr int kCharStep = 17;
        const int total_h = len * kCharStep - 1;
        const int start_y = kColY + 6 + (112 - total_h) / 2;
        const int text_x = cx + (kColW - 12) / 2;
        const uint16_t on_fg = v.locked ? blend_rgb565(dark, col_accent, 45) : dark;
        const uint16_t off_fg = v.locked ? blend_rgb565(white, slot_bg, 45) : white;
        for (int i = 0; i < len; ++i) {
            const int char_y = start_y + i * kCharStep;
            char ch[2] = {label[i], 0};
            if (is_fill_col) {
                const bool in_fill = fill_h > 0 && (char_y + 8) >= fill_y;
                const bool crosses = fill_h > 0 && char_y < fill_y && (char_y + 16) > fill_y;
                if (crosses) {
                    view_rect(u, text_x, char_y, 12, 16, in_fill ? col_accent : slot_bg);
                }
                view_text(u, text_x, char_y, 2, in_fill ? on_fg : off_fg, ch, 1);
            } else {
                view_text(u, text_x, char_y, 2, is_on ? on_fg : off_fg, ch, 1);
            }
        }

        if (is_sel) {
            view_rect(u, cx, kColY, kColW, 2, frame_c);
            view_rect(u, cx, kColY + kColH - 2, kColW, 2, frame_c);
            view_rect(u, cx, kColY, 2, kColH, frame_c);
            view_rect(u, cx + kColW - 2, kColY, 2, kColH, frame_c);
            view_rect(u, cx + 10, kColY + kColH + 2, kColW - 20, 2, frame_c);
        }
    }

    if (v.input_peak) {
        draw_input_peak_footer(u);
    } else {
        view_rect(u, 0, 148, 320, 1, hdr_muted);
        const char *footer = v.message ? v.message : "E1 SEL/CLK EDIT/2X MENU  E2 ON/OFF";
        view_text(u, 8, 156, 1, hdr_white, footer, 51);
    }
}

inline void draw_tuner_chrome(resona_ui *u, const View &v) {
    const uint16_t dark = RESONA_RGB(16, 22, 30);
    const uint16_t white = RESONA_RGB(244, 246, 240);
    const uint16_t muted = RESONA_RGB(151, 166, 177);
    const uint16_t accent = rgb565(kTunerColor);
    const uint16_t hdr_title = v.locked ? blend_rgb565(white, dark, 45) : white;
    const uint16_t hdr_right = v.locked ? blend_rgb565(accent, dark, 45) : accent;
    const uint16_t row_fg = v.locked ? blend_rgb565(white, dark, 45) : white;
    const uint16_t row_muted = v.locked ? blend_rgb565(muted, dark, 45) : muted;

    // Paint top header strip (y = 0..32) without touching strobe area (y = 33..147).
    view_rect(u, 0, 0, 320, 33, dark);
    view_rect(u, 0, 0, 320, 3, hdr_right);
    view_text(u, 8, 9, 2, hdr_title, "TUNER", 12);
    if (v.locked) draw_locked_badge(u, 108, 13, dark, white);
    if (v.tuner_reference) {
        const int ref_x = 306 - resona_ui_text_width(2, v.tuner_reference);
        view_text(u, ref_x, 9, 2, hdr_right, v.tuner_reference, 14);
    }
    view_rect(u, 8, 31, 304, 1, row_muted);

    // Paint bottom footer strip (y = 148..171).
    view_rect(u, 0, 148, 320, 24, dark);
    view_rect(u, 0, 148, 320, 1, row_muted);
    view_text(u, 8, 156, 1, row_fg, "MUTED   E2 TURN A4 / PRESS EXIT", 51);
}

inline void draw_view(resona_ui *u, const View &v) {
    const uint16_t dark = RESONA_RGB(16, 22, 30);
    const uint16_t white = RESONA_RGB(244, 246, 240);
    const uint16_t muted = RESONA_RGB(151, 166, 177);
    const uint16_t accent = v.page == Page::Tuner ? rgb565(kTunerColor) :
                            v.page == Page::ConfirmReset ? (v.selected == 1 ? RESONA_RGB(235, 65, 64) : rgb565(kTunerColor)) :
                            v.page == Page::Menu ? effect_accent(v.menu_accent_mode) :
                            effect_accent(v.mode);

    char upper_name[20]{};
    const char *raw_name = (v.mode >= 0 && v.mode < kEffectCount) ? kEffects[v.mode].name : "Tuner";
    view_upper(raw_name, upper_name, sizeof(upper_name));

    if (v.page == Page::Chain) {
        draw_chain_view(u, v, upper_name);
        return;
    }

    if (v.page == Page::Tuner) {
        view_rect(u, 0, 0, 320, 172, dark);
        draw_tuner_chrome(u, v);
        return;
    }

    const bool effect = v.page == Page::Effect;
    const bool lit = effect && v.active;
    const bool pitch = effect && v.mode == kEffectPitch;
    const bool fill_screen = effect && (v.mode == kEffectPitch || v.mode == kEffectRetrorizer ||
                                        v.mode == kEffectTapeStop);
    const bool slicer = effect && v.mode == kEffectSlicer;
    const int raw_prog = pitch ? v.bend_progress :
                         v.mode == kEffectRetrorizer ? v.retro_progress : v.tape_progress;
    const int progress = raw_prog < 0 ? 0 : raw_prog > 1000 ? 1000 : raw_prog;
    const int fill = progress * 320 / 1000;
    const uint16_t bg = lit ? accent : dark;
    const uint16_t fg = lit ? dark : white;
    const uint16_t sub = lit ? dark : muted;
    const char *effect_hint = v.multi_fx_mode
        ? "E1 SEL/CLK CHAIN/2X MENU  E2 EDIT/ON"
        : "E1 SELECT / HOLD LOCK / 2X MENU  E2 EDIT / ON";

    int name_len = 0;
    while (upper_name[name_len]) ++name_len;

    view_rect(u, 0, 0, 320, 172, bg);
    if (fill_screen) {
        view_rect(u, 0, 0, 320, 172, dark);
        if (fill > 0) view_rect(u, 0, 0, fill, 172, accent);
    }

    if (effect) {
        if (fill_screen) {
            const uint16_t p_on = v.locked ? blend_rgb565(dark, accent, 45) : dark;
            const uint16_t p_off = v.locked ? blend_rgb565(white, dark, 45) : white;
            const uint16_t p_bar = v.locked ? blend_rgb565(white, dark, 45) : white;
            const uint16_t p_div = v.locked ? blend_rgb565(muted, dark, 45) : muted;
            const bool scrollable = v.total > 6;
            const int value_right = scrollable ? 304 : 306;

            view_rect(u, 0, 0, 320, 3, p_div);
            pitch_text(u, fill, 12, 9, 3, dark, accent, accent, dark, upper_name, 12);
            view_rect(u, 254, 7, 56, 24, dark);
            view_text(u, 264, 11, 2, white, v.ready ? (v.active ? "ON" : "OFF") : "DSP", 3);
            if (v.locked) {
                const int lock_y = v.other_active_mask ? 9 : 14;
                draw_locked_badge(u, 205, lock_y, dark, white);
            }
            draw_other_active_bars(u, v.other_active_mask, v.locked, fill > 210, dark);
            for (int i = 0; i < v.count && i < 6; ++i) {
                const int y = 37 + i * 16;
                if (v.first + i == v.selected) view_rect(u, 8, y - 2, 3, 14, p_bar);
                pitch_text(u, fill, 17, y, 2, p_on, p_off, accent, dark, v.rows[i].label, 15);
                const int x = value_right - resona_ui_text_width(2, v.rows[i].value);
                pitch_text(u, fill, x, y, 2, p_on, p_off, accent, dark, v.rows[i].value, 12);
            }
            if (scrollable) {
                const uint16_t arrow_c = fill >= 313 ? p_on : p_bar;
                if (v.first > 0) draw_scroll_arrow(u, 310, 38, true, arrow_c);
                if (v.first + v.count < v.total) draw_scroll_arrow(u, 310, 124, false, arrow_c);
            }
            pitch_text(u, fill, 12, 135, 1, p_on, p_off, accent, dark, v.message, 35);
            if (pitch && v.bend_value) {
                const int x = 306 - resona_ui_text_width(1, v.bend_value);
                pitch_text(u, fill, x, 135, 1, p_on, p_off, accent, dark, v.bend_value, 16);
            }
            if (v.input_peak) {
                draw_input_peak_footer(u);
            } else {
                view_rect(u, 8, 147, 304, 1, p_div);
                pitch_text(u, fill, 8, 156, 1, p_on, p_off, accent, dark, effect_hint, 51);
            }
            return;
        }

        const uint16_t row_fg = v.locked ? blend_rgb565(fg, bg, 45) : fg;
        const uint16_t row_sel_fg = v.locked ? blend_rgb565(accent, dark, 45) : accent;
        const uint16_t row_bar = v.locked ? blend_rgb565(lit ? dark : accent, bg, 45) : (lit ? dark : accent);
        const uint16_t row_sub = v.locked ? blend_rgb565(sub, bg, 45) : sub;

        view_rect(u, 0, 0, 320, 3, lit ? dark : accent);
        const int title_scale = name_len <= 10 ? 3 : 2;
        const int title_y = title_scale == 3 ? 9 : 13;
        view_text(u, 12, title_y, title_scale, lit ? dark : accent, upper_name, 16);
        view_rect(u, 254, 7, 56, 24, lit ? dark : accent);
        view_text(u, 264, 11, 2, lit ? white : dark, lit ? "ON" : (v.ready ? "OFF" : "DSP"), 3);
        if (v.locked) {
            const int lock_y = v.other_active_mask ? 9 : 14;
            draw_locked_badge(u, 205, lock_y, dark, white);
        }
        draw_other_active_bars(u, v.other_active_mask, v.locked, lit, dark);

        const int max_rows = slicer ? 4 : 6;
        const bool scrollable = !slicer && v.total > max_rows;
        const int value_right = scrollable ? 304 : 306;
        for (int i = 0; i < v.count && i < max_rows; ++i) {
            const int y = 37 + i * 16;
            const bool selected = v.first + i == v.selected;
            if (selected) view_rect(u, 8, y - 2, 3, 14, row_bar);
            view_text(u, 17, y, 2, selected && !lit ? row_sel_fg : row_fg, v.rows[i].label, 15);
            const int x = value_right - resona_ui_text_width(2, v.rows[i].value);
            view_text(u, x, y, 2, row_fg, v.rows[i].value, 12);
        }
        if (scrollable) {
            if (v.first > 0) draw_scroll_arrow(u, 310, 38, true, row_bar);
            if (v.first + v.count < v.total) draw_scroll_arrow(u, 310, 124, false, row_bar);
        }
        if (slicer) {
            for (unsigned step = 0; step < 16; ++step) {
                const bool gate = slice_step_on(v.slice_pattern, step);
                const int x = 9 + int(step) * 19;
                // Each marked step opens for its first half, then closes.
                view_rect(u, x, 115, 8, 17, gate ? (lit ? dark : accent) : muted);
                view_rect(u, x + 9, 124, 8, 8, lit ? dark : muted);
                if (int(step) == v.slice_step) view_rect(u, x, 135, 17, 3, white);
            }
            if (v.message) view_text(u, 12, 139, 1, row_sub, v.message, 48);
        } else {
            if (v.message) view_text(u, 12, 135, 1, row_sub, v.message, 48);
        }
        if (v.input_peak) {
            draw_input_peak_footer(u);
        } else {
            view_rect(u, 8, 147, 304, 1, row_sub);
            view_text(u, 8, 156, 1, row_fg, effect_hint, 51);
        }
        return;
    }

    const char *title = v.page == Page::Midi ? "MIDI" :
                        v.page == Page::MidiMenu ? "MIDI SETTINGS" :
                        v.page == Page::ConfirmReset ? "RESET DEFAULTS" :
                        v.page == Page::Tuner ? "TUNER" : "GLOBAL MENU";
    const uint16_t hdr_title = v.locked ? blend_rgb565(white, dark, 45) : white;
    const uint16_t hdr_right = v.locked ? blend_rgb565(accent, dark, 45) : accent;
    const uint16_t row_sel_bg = v.locked ? blend_rgb565(accent, dark, 45) : accent;
    const uint16_t row_sel_fg = v.locked ? blend_rgb565(dark, row_sel_bg, 50) : dark;
    const uint16_t row_fg = v.locked ? blend_rgb565(white, dark, 45) : white;
    const uint16_t row_muted = v.locked ? blend_rgb565(muted, dark, 45) : muted;

    view_rect(u, 0, 0, 320, 3, hdr_right);
    view_text(u, 8, 9, 2, hdr_title, title, 20);
    if (v.locked) {
        draw_locked_badge(u, v.page == Page::Tuner ? 110 : 192, 13, dark, white);
    }
    if (v.page == Page::Tuner && v.tuner_reference) {
        const int ref_x = 306 - resona_ui_text_width(2, v.tuner_reference);
        view_text(u, ref_x, 9, 2, hdr_right, v.tuner_reference, 14);
    } else if (v.page != Page::ConfirmReset) {
        view_text(u, 234, 13, 1, hdr_right, upper_name, 14);
    }
    view_rect(u, 8, 31, 304, 1, row_muted);
    if (v.page == Page::ConfirmReset) {
        view_text(u, 14, 42, 1, row_fg, "Reset all params, MIDI and settings?", 46);
        const char *choices[2] = {"Cancel", "Reset"};
        for (int i = 0; i < 2; ++i) {
            const int y = 66 + i * 22;
            const bool selected = (i == v.selected);
            if (selected) view_rect(u, 8, y - 2, 300, 17, row_sel_bg);
            view_text(u, 14, y, 2, selected ? row_sel_fg : row_fg, choices[i], 12);
        }
    } else if (v.page != Page::Tuner) {
        const int count = v.count;
        for (int i = 0; i < count; ++i) {
            const int y = 37 + i * 16;
            const bool selected = v.first + i == v.selected;
            if (selected) view_rect(u, 8, y - 2, 300, 15, row_sel_bg);
            const uint16_t color = selected ? row_sel_fg : row_fg;
            view_text(u, 14, y, 2, color, v.rows[i].label, 15);
            if (v.rows[i].value) view_text(u, 200, y, 2, color, v.rows[i].value, 9);
        }
        if (v.first > 0) draw_scroll_arrow(u, 310, 38, true, hdr_right);
        if (v.first + count < v.total) draw_scroll_arrow(u, 310, 124, false, hdr_right);
        if (v.message) view_text(u, 8, 136, 1, row_muted, v.message, 50);
    }
    if (v.input_peak && v.page != Page::Tuner) {
        draw_input_peak_footer(u);
    } else {
        view_rect(u, 0, 148, 320, 1, row_muted);
        const char *hint = v.page == Page::Tuner ? "MUTED   E2 TURN A4 / PRESS EXIT" :
                           v.page == Page::Midi ? "E1 SELECT   E2 EDIT / PRESS BACK" :
                           v.page == Page::ConfirmReset ? "E1 SELECT / PRESS CONFIRM   E2 CANCEL" :
                                                 "E1 SELECT / PRESS OPEN   E2 PRESS BACK";
        view_text(u, 8, 156, 1, row_fg, hint, 51);
    }
}

} // namespace momentary_fx
#endif
