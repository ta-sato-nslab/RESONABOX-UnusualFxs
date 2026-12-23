#pragma once
#include <resona/module.h>
#include "strobe.h"

namespace momentary_fx {

inline void draw_strobe(const resona_ui *ui, const StrobeFrame &frame)
{
    if (!ui || !ui->text || !ui->rect) return;
    constexpr uint16_t mint = 0x5f32, amber = 0xfd26, white = 0xef7d;
    constexpr uint16_t muted = 0x8c91, rail = 0x2129;
    const bool present = frame.note >= 0 && frame.note <= 127;
    const bool locked = present && frame.needle_centered;
    const uint16_t accent = !present ? muted : locked ? mint : amber;

    if (present) {
        constexpr const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        ui->text(ui->ctx, 24, 40, 4, white, names[frame.note % 12]);
        const int octave = frame.note / 12 - 1;
        char oct[3] = {0, 0, 0};
        if (octave < 0) { oct[0] = '-'; oct[1] = '1'; }
        else if (octave >= 10) { oct[0] = '1'; oct[1] = '0'; }
        else oct[0] = char('0' + octave);
        ui->text(ui->ctx, 77, 53, 2, muted, oct);

        int c = frame.cents_tenths;
        if (c < -500) c = -500;
        if (c > 500) c = 500;
        const unsigned mag = unsigned(c < 0 ? -c : c);
        char value[] = {c < 0 ? '-' : '+', char('0' + mag / 100),
                        char('0' + (mag / 10) % 10), '.', char('0' + mag % 10), 0};
        ui->text(ui->ctx, 188, 41, 2, white, value);
        ui->text(ui->ctx, 264, 49, 1, muted, "CENT");
        ui->text(ui->ctx, 188, 65, 1, muted, locked ? "CENTER" : c < 0 ? "FLAT" : "SHARP");
    } else {
        ui->text(ui->ctx, 24, 43, 3, muted, "--");
        ui->text(ui->ctx, 188, 46, 2, muted, "WAITING");
        ui->text(ui->ctx, 188, 65, 1, muted, "PLAY A NOTE");
    }

    constexpr int left = 24, right = 296, center = 160;
    // The scale spans -50 to +50 cents.
    ui->rect(ui->ctx, left, 94, right - left, 2, rail);
    for (int i = -5; i <= 5; ++i) {
        const int x = center + i * 27;
        const int h = i == 0 ? 14 : i % 2 == 0 ? 9 : 5;
        ui->rect(ui->ctx, x - 1, 94 - h / 2, 2, h, i == 0 ? muted : rail);
    }
    if (present) {
        int c = frame.cents_tenths;
        if (c < -500) c = -500;
        if (c > 500) c = 500;
        const int x = center + (locked ? 0 : c * 130 / 500);
        // A broad base and narrow tip keep the pointer visible over the scale.
        ui->rect(ui->ctx, x - 4, 80, 9, 3, accent);
        ui->rect(ui->ctx, x - 3, 83, 7, 3, accent);
        ui->rect(ui->ctx, x - 2, 86, 5, 3, accent);
        ui->rect(ui->ctx, x - 1, 89, 3, 4, accent);
        ui->rect(ui->ctx, x, 93, 2, 10, accent);
    }
    ui->text(ui->ctx, left, 103, 1, muted, "-50");
    ui->text(ui->ctx, center - 3, 103, 1, muted, "0");
    ui->text(ui->ctx, right - 18, 103, 1, muted, "+50");

    constexpr int top = 114, height = 20;
    constexpr int period = 38, bar_width = 12;
    const int offset = present ? int((uint32_t(frame.phase & 1023u) * period) / 1024u) : 0;
    ui->rect(ui->ctx, left, top, right - left, height, rail);
    for (int x = left - period + offset; x < right; x += period) {
        const int end = x + bar_width;
        const int a = x < left ? left : x;
        const int b = end > right ? right : end;
        if (b > a) ui->rect(ui->ctx, a, top, b - a, height, present ? white : muted);
    }
}

} // namespace momentary_fx
