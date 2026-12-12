#pragma once
#include <FastLED.h>
#include <math.h>
#include "effect_ids.h"

// ============================================================================
// MSEP SHARED 43-EFFECT ENGINE & FLEET BUILDING-BLOCK RENDERER
// Used by BOTH live Wi-Fi Command Sync (Opcode 0x10 / 0x11) and ROM Fleet Shows
// ============================================================================

struct FleetCommandBlock {
    uint8_t  shirtMask;      // Bit 0..7 = Floats 1..8 (0xFF = all)
    uint8_t  effectId;       // 0..42 (43 generic effects) or 100..102 (special directives)
    uint8_t  layerMask;      // Bit 0 = Front, Bit 1 = Back, Bit 2 = Fairy (0x07 = all)
    uint8_t  paletteMode;    // 0 = Float Theme, 1 = Color A, 2 = Dual A/B, 3 = Rainbow/Shirt, 4 = Starlight White
    CRGB     colorA;
    CRGB     colorB;
    uint16_t bpm;
    int8_t   direction;      // +1 or -1
    uint8_t  staggerMode;    // 0=None, 1=Fwd, 2=Rev, 3=Center-Out, 4=Ping-Pong
    uint16_t staggerMs;      // Per-shirt delay in ms (0..2000)
    uint32_t sharedClockMs;  // Leader-synchronized show/effect clock in ms
    uint8_t  envelope;       // 0..255 master intensity envelope (fade-in / fade-out)
    uint8_t  flags;          // Bit 0 = active, Bit 1 = holdBaselineWhenUnmasked
};

static inline uint32_t msepHash32(uint32_t x) {
    x = ((x >> 16) ^ x) * 0x45d9f3bU;
    x = ((x >> 16) ^ x) * 0x45d9f3bU;
    return (x >> 16) ^ x;
}

static inline float msepHashF(uint32_t x) {
    return (float)(msepHash32(x) & 0xFFFFU) / 65535.0f;
}

static inline CRGB msepBlendRgb(const CRGB& a, const CRGB& b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    return CRGB(
        (uint8_t)(a.r + (b.r - a.r) * t),
        (uint8_t)(a.g + (b.g - a.g) * t),
        (uint8_t)(a.b + (b.b - a.b) * t)
    );
}

// Compute per-shirt stagger offset in ms (floatIdx: 0..6; Mickey #8 locks to Snail = 3)
static inline int32_t computeShirtStaggerOffsetMs(uint8_t floatIdx, uint8_t staggerMode, uint16_t staggerMs, uint32_t clockMs, uint16_t bpm) {
    if (staggerMode == STAGGER_NONE || staggerMs == 0) return 0;
    if (floatIdx > 6) floatIdx = 3;
    if (staggerMode == STAGGER_FORWARD) {
        return (int32_t)floatIdx * (int32_t)staggerMs;
    } else if (staggerMode == STAGGER_REVERSE) {
        return (int32_t)(6 - floatIdx) * (int32_t)staggerMs;
    } else if (staggerMode == STAGGER_CENTER_OUT) {
        int dist = abs((int)floatIdx - 3);
        return (int32_t)dist * (int32_t)staggerMs;
    } else if (staggerMode == STAGGER_PING_PONG) {
        uint32_t rawCycle = (uint32_t)((60000UL / (uint32_t)max((uint16_t)20, bpm)) * 4UL);
        uint32_t cycleMs = (rawCycle > 1200U) ? rawCycle : 1200U;
        bool rev = ((clockMs / cycleMs) % 2) == 1;
        return rev ? ((int32_t)(6 - floatIdx) * (int32_t)staggerMs) : ((int32_t)floatIdx * (int32_t)staggerMs);
    }
    return 0;
}

// Evaluate any of the 43 generic solo effects for a single pixel
static inline CRGB evalSharedEffectPixel(
    uint8_t effectId,
    uint16_t idx,
    uint16_t totalLeds,
    float nx,
    float ny,
    uint32_t tMs,
    uint16_t bpm,
    int8_t dir,
    const CRGB& colA,
    const CRGB& colB,
    bool isFairy
) {
    float beatMs = 60000.0f / (float)max((uint16_t)20, bpm);
    float normTime = (float)tMs / beatMs;
    float normPos = (float)idx / (float)max((uint16_t)1, totalLeds);
    float dSign = (dir < 0) ? -1.0f : 1.0f;

    switch (effectId) {
        // --- Utility (0..2) ---
        case EFF_OFF:
            return CRGB::Black;

        case EFF_PHOTO_MODE:
            return colA;

        case EFF_RAINBOW_CYCLE: {
            uint8_t hue = (uint8_t)((int32_t)(normTime * 42.0f * dSign) + (int32_t)(normPos * 255.0f));
            return CHSV(hue, 255, 255);
        }

        // --- Sparkles (3..7) ---
        case EFF_STEADY_SPARKLE: {
            CRGB c = colA;
            uint32_t tick = tMs / 65;
            if (msepHashF(idx * 37U + tick * 131U) > 0.94f) c = CRGB(255, 250, 235);
            return c;
        }

        case EFF_SPARKLE_STORM: {
            uint32_t tick = tMs / 45;
            float h = msepHashF(idx * 53U + tick * 97U);
            if (h > 0.80f) return CRGB::White;
            if (h > 0.60f) return colA;
            CRGB dim = colA;
            dim.nscale8_video(45);
            return dim;
        }

        case EFF_PIXIE_DUST: {
            uint32_t tick = tMs / 70;
            float h = msepHashF(idx * 71U + tick * 173U);
            if (h > 0.88f) return CRGB(255, 230, 140);
            if (h > 0.72f) return colB;
            CRGB dim = colA;
            dim.nscale8_video(60);
            return dim;
        }

        case EFF_CONFETTI: {
            uint32_t tick = tMs / 90;
            float h = msepHashF(idx * 41U + tick * 211U);
            if (h > 0.82f) return CHSV((uint8_t)(msepHash32(idx + tick) & 0xFF), 240, 255);
            CRGB dim = colA;
            dim.nscale8_video(30);
            return dim;
        }

        case EFF_CINDERELLA_TWINKLE: {
            float tw = 0.5f + 0.5f * sinf(normTime * 3.2f + idx * 1.73f);
            float sh = powf(tw, 3.0f);
            return msepBlendRgb(CRGB(30, 120, 255), CRGB(235, 248, 255), sh);
        }

        // --- Glows & Ambient (8..15) ---
        case EFF_COLOR_MATCH: {
            CRGB c = colA;
            uint8_t br = 210 + (uint8_t)(45.0f * (0.5f + 0.5f * sinf(normTime * 1.8f + idx * 0.4f)));
            c.nscale8_video(br);
            return c;
        }

        case EFF_PULSE: {
            CRGB c = colA;
            float breath = 0.25f + 0.75f * (0.5f + 0.5f * sinf(normTime * 3.1415926f));
            c.nscale8_video((uint8_t)(breath * 255.0f));
            return c;
        }

        case EFF_FILAMENT_GLOW: {
            float warm = 0.72f + 0.28f * sinf(normTime * 2.1f + idx * 0.9f);
            CRGB c = msepBlendRgb(CRGB(255, 145, 30), CRGB(255, 220, 130), warm);
            c.nscale8_video((uint8_t)(warm * 255.0f));
            return c;
        }

        case EFF_CANDLE_FLICKER: {
            float fl = 0.65f + 0.20f * sinf(normTime * 4.5f + idx * 17.3f) + 0.15f * sinf(normTime * 9.8f + idx * 37.7f);
            fl = fmaxf(0.35f, fminf(1.0f, fl));
            CRGB c = colA;
            c.nscale8_video((uint8_t)(fl * 255.0f));
            return c;
        }

        case EFF_TIDAL_RIPPLE: {
            float dist = fminf(1.0f, hypotf(nx - 0.5f, ny - 0.5f) / 0.72f);
            float w = 0.5f + 0.5f * sinf((normTime * 2.4f * dSign) - dist * 7.8f);
            float eff = 0.18f + 0.82f * powf(w, 1.8f);
            CRGB c = colA;
            c.nscale8_video((uint8_t)(eff * 255.0f));
            return c;
        }

        case EFF_DIM_GLOW: {
            CRGB c = colA;
            c.nscale8_video(70);
            return c;
        }

        case EFF_HEARTBEAT: {
            float p = fmodf(normTime * 0.85f, 1.0f);
            float beat = 0.18f;
            if (p < 0.14f) beat = 0.18f + 0.82f * sinf((p / 0.14f) * 3.14159f);
            else if (p >= 0.22f && p < 0.34f) beat = 0.18f + 0.62f * sinf(((p - 0.22f) / 0.12f) * 3.14159f);
            CRGB c = colA;
            c.nscale8_video((uint8_t)(beat * 255.0f));
            return c;
        }

        case EFF_TWO_TONE_FADE: {
            float mix = 0.5f + 0.5f * sinf(normTime * 2.0f + (nx * 1.5f));
            return msepBlendRgb(colA, colB, mix);
        }

        // --- Flashes & Strobes (16..19) ---
        case EFF_FLASH_SLOW: {
            bool on = ((int)(normTime) % 2) == 0;
            return on ? colA : CRGB::Black;
        }

        case EFF_FIREWORKS: {
            float cycle = fmodf(normTime * 0.55f, 1.0f);
            float dist = fminf(1.0f, hypotf(nx - 0.5f, ny - 0.5f) / 0.72f);
            float ring = fabsf(dist - cycle);
            if (ring < 0.14f) {
                float inten = (1.0f - ring / 0.14f) * (1.0f - cycle * 0.65f);
                CRGB c = msepBlendRgb(CRGB::White, colA, dist);
                c.nscale8_video((uint8_t)(fmaxf(0.0f, inten) * 255.0f));
                return c;
            }
            return CRGB::Black;
        }

        case EFF_PAPARAZZI: {
            uint32_t tick = tMs / 55;
            if (msepHashF(idx * 29U + tick * 157U) > 0.92f) return CRGB::White;
            CRGB dim = colA;
            dim.nscale8_video(35);
            return dim;
        }

        case EFF_DOUBLE_BLINK: {
            float p = fmodf(normTime * 0.75f, 1.0f);
            bool on = (p < 0.12f) || (p >= 0.20f && p < 0.32f);
            return on ? colA : CRGB::Black;
        }

        // --- Chases & Waves (20..30) ---
        case EFF_CHASE: {
            float head = fmodf(normTime * 0.45f, 1.0f);
            if (dir < 0) head = 1.0f - head;
            float d = fabsf(normPos - head);
            if (d > 0.5f) d = 1.0f - d;
            float inten = (d < 0.10f) ? (0.15f + 0.85f * (1.0f - d / 0.10f)) : 0.15f;
            CRGB c = colA;
            c.nscale8_video((uint8_t)(inten * 255.0f));
            return c;
        }

        case EFF_COMET: {
            float head = fmodf(normTime * 0.50f, 1.0f);
            if (dir < 0) head = 1.0f - head;
            float dist = head - normPos;
            if (dir < 0) dist = normPos - head;
            if (dist < 0.0f) dist += 1.0f;
            float tail = (dist < 0.28f) ? powf(1.0f - (dist / 0.28f), 2.2f) : 0.0f;
            CRGB c = (dist < 0.03f) ? CRGB::White : colA;
            c.nscale8_video((uint8_t)(tail * 255.0f));
            return c;
        }

        case EFF_SCANNER: {
            float head = 0.5f + 0.48f * sinf(normTime * 2.2f * dSign);
            float d = fabsf(nx - head);
            float inten = (d < 0.18f) ? powf(1.0f - d / 0.18f, 1.6f) : 0.06f;
            CRGB c = colA;
            c.nscale8_video((uint8_t)(inten * 255.0f));
            return c;
        }

        case EFF_MARQUEE: {
            int step = (int)(normTime * 3.0f * dSign);
            bool on = (((int)idx + step + 3000) % 3) != 0;
            CRGB c = colA;
            if (!on) c.nscale8_video(30);
            return c;
        }

        case EFF_MOUSE_SCAMPER:
        case EFF_FLASHLIGHT: {
            float hx = 0.5f + 0.36f * sinf(normTime * 1.4f * dSign);
            float hy = 0.5f + 0.36f * cosf(normTime * 1.0f);
            float d = hypotf(nx - hx, ny - hy);
            float beam = expf(-(d * d) / 0.045f);
            CRGB c = (d < 0.10f) ? msepBlendRgb(colA, CRGB::White, 0.5f) : colA;
            c.nscale8_video((uint8_t)((0.10f + 0.90f * beam) * 255.0f));
            return c;
        }

        case EFF_TRAVELING_WAVE: {
            float w = 0.5f + 0.5f * sinf(normTime * 3.14159f * dSign - nx * 6.28318f);
            CRGB c = msepBlendRgb(colB, colA, w);
            c.nscale8_video((uint8_t)((0.20f + 0.80f * w) * 255.0f));
            return c;
        }

        case EFF_DUAL_CHASE: {
            float h1 = fmodf(normTime * 0.45f, 1.0f);
            float h2 = 1.0f - h1;
            float d = fminf(fabsf(normPos - h1), fabsf(normPos - h2));
            float inten = (d < 0.09f) ? (1.0f - d / 0.09f) : 0.12f;
            CRGB c = (fabsf(normPos - h1) < fabsf(normPos - h2)) ? colA : colB;
            c.nscale8_video((uint8_t)(inten * 255.0f));
            return c;
        }

        case EFF_BARBER_POLE: {
            float coord = fmodf((nx * 2.0f + ny * 2.0f) - normTime * 0.6f * dSign + 100.0f, 1.0f);
            if (coord < 0.33f) return colA;
            if (coord < 0.66f) return CRGB::White;
            return colB;
        }

        case EFF_TRIPLET_CHASE: {
            int grp = ((int)(idx / 3) + (int)(normTime * 2.5f * dSign) + 3000) % 3;
            if (grp == 0) return colA;
            if (grp == 1) return colB;
            return CRGB(255, 240, 200);
        }

        case EFF_SPOTLIGHT_SWAP: {
            bool left = ((int)(normTime * 1.5f) % 2) == 0;
            bool inSpot = left ? (nx < 0.5f) : (nx >= 0.5f);
            return inSpot ? colA : colB;
        }

        // --- Wipes & Sweeps (31..42) ---
        case EFF_COLOR_WIPE: {
            float p = fmodf(normTime * 0.25f, 1.0f);
            float pos = (dir < 0) ? (1.0f - normPos) : normPos;
            bool lit = (p < 0.5f) ? (pos <= p * 2.0f) : (pos > (p - 0.5f) * 2.0f);
            return lit ? colA : CRGB::Black;
        }

        case EFF_WIPE_BOTTOM_UP:
        case EFF_WIPE_TOP_DOWN:
        case EFF_WIPE_LEFT_RIGHT:
        case EFF_WIPE_RIGHT_LEFT:
        case EFF_WIPE_DIAG_BL_TR:
        case EFF_WIPE_DIAG_BR_TL:
        case EFF_WIPE_DIAG_TL_BR:
        case EFF_WIPE_DIAG_TR_BL:
        case EFF_WIPE_CENTER_OUT: {
            float u = 0.0f;
            if (effectId == EFF_WIPE_BOTTOM_UP)       u = 1.0f - ny;
            else if (effectId == EFF_WIPE_TOP_DOWN)   u = ny;
            else if (effectId == EFF_WIPE_LEFT_RIGHT) u = nx;
            else if (effectId == EFF_WIPE_RIGHT_LEFT) u = 1.0f - nx;
            else if (effectId == EFF_WIPE_DIAG_BL_TR) u = (nx + (1.0f - ny)) * 0.5f;
            else if (effectId == EFF_WIPE_DIAG_BR_TL) u = ((1.0f - nx) + (1.0f - ny)) * 0.5f;
            else if (effectId == EFF_WIPE_DIAG_TL_BR) u = (nx + ny) * 0.5f;
            else if (effectId == EFF_WIPE_DIAG_TR_BL) u = ((1.0f - nx) + ny) * 0.5f;
            else                                      u = fminf(1.0f, hypotf(nx - 0.5f, ny - 0.5f) / 0.72f);

            if (dir < 0) u = 1.0f - u;
            float p = fmodf(normTime * 0.25f, 1.0f);
            bool lit = false;
            bool edge = false;
            if (p < 0.42f) {
                float head = p / 0.42f;
                lit = (u <= head);
                edge = fabsf(u - head) < 0.055f;
            } else if (p < 0.58f) {
                lit = true;
            } else {
                float head = (p - 0.58f) / 0.42f;
                lit = (u > head);
                edge = fabsf(u - head) < 0.055f;
            }
            if (!lit) return CRGB::Black;
            return edge ? msepBlendRgb(colA, CRGB::White, 0.45f) : colA;
        }

        case EFF_CURTAIN_WIPE: {
            float d = fabsf(nx - 0.5f) * 2.0f;
            float p = fmodf(normTime * 0.30f, 1.0f);
            float head = (p < 0.5f) ? (p * 2.0f) : (2.0f - p * 2.0f);
            return (d <= head) ? colA : CRGB::Black;
        }

        case EFF_RANDOM_DISSOLVE: {
            float p = fmodf(normTime * 0.25f, 1.0f);
            float thr = msepHashF(idx * 97U + 13U);
            bool lit = (p < 0.5f) ? (thr <= p * 2.0f) : (thr > (p - 0.5f) * 2.0f);
            return lit ? colA : CRGB::Black;
        }

        default:
            return colA;
    }
}
