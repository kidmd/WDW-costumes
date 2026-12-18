import re

with open('simulator/app.js', 'r', encoding='utf-8') as f:
    text = f.read()

# 1. Add getCostumeNormalizedLoopCoord right before evalGlobalPattern
paced_coord_func = """// Reparameterizes the 562-LED closed loop into a physically balanced progress space [0.0, 1.0)
// Gives generous, graceful pacing to the fairy lights (20% of cycle for each 25-LED strand),
// so waves and sweeps deliberately slow down along the ribcage and shoulders instead of flashing by.
function getCostumeNormalizedLoopCoord(index) {
    if (typeof currentHardwareMode === 'undefined' || currentHardwareMode !== 'full_costume') {
        return index / Math.max(1, (typeof leds !== 'undefined' ? leds.length : 200));
    }

    // Segment 0: Front 16x16 Panel (0..255) -> 30% of wave duration (0.00 to 0.30)
    if (index >= 0 && index <= 255) {
        return (index / 256.0) * 0.30;
    }
    // Segment 1: Right Fairy Loop (256..280, 25 LEDs) -> 20% of wave duration (0.30 to 0.50)
    // Slower speed: ~6.8x more time per LED than panel pixels!
    else if (index >= 256 && index <= 280) {
        return 0.30 + ((index - 256) / 25.0) * 0.20;
    }
    // Segment 2: Back 16x16 Panel (281..536) -> 30% of wave duration (0.50 to 0.80)
    else if (index >= 281 && index <= 536) {
        return 0.50 + ((index - 281) / 256.0) * 0.30;
    }
    // Segment 3: Left Fairy Loop (537..561, 25 LEDs) -> 20% of wave duration (0.80 to 1.00)
    // Slower speed: ~6.8x more time per LED than panel pixels!
    else if (index >= 537 && index <= 561) {
        return 0.80 + ((index - 537) / 25.0) * 0.20;
    }
    return (index % 562) / 562.0;
}
window.getCostumeNormalizedLoopCoord = getCostumeNormalizedLoopCoord;

"""

if 'function getCostumeNormalizedLoopCoord(' not in text:
    target_eval = 'function evalGlobalPattern('
    text = text.replace(target_eval, paced_coord_func + target_eval, 1)
    print("Added getCostumeNormalizedLoopCoord function!")
else:
    print("getCostumeNormalizedLoopCoord already present.")

# 2. Update traveling_wave
old_traveling_wave = """        case 'traveling_wave': {
            const sm = getSpatialMetrics();
            const wavePeriodMs = Math.max(1200, beatMs * 3.0);
            const waveCycle = (timeMs % wavePeriodMs) / wavePeriodMs;
            const headX = (dir === -1) ? (1.0 - waveCycle) : waveCycle;
            const ledX = (sm && sm.normX && sm.normX[index] !== undefined) ? sm.normX[index] : (index / Math.max(1, totalLeds));
            const waveWidth = 0.14;
            const dist = Math.abs(ledX - headX);
            if (dist < waveWidth) {"""

new_traveling_wave = """        case 'traveling_wave': {
            const wavePeriodMs = Math.max(1200, beatMs * 3.0);
            const waveCycle = (timeMs % wavePeriodMs) / wavePeriodMs;
            
            let dist;
            let waveWidth;
            if (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume') {
                const head = (dir === -1) ? (1.0 - waveCycle) : waveCycle;
                const ledCoord = getCostumeNormalizedLoopCoord(index);
                const directDist = Math.abs(ledCoord - head);
                dist = Math.min(directDist, 1.0 - directDist); // Modular circular distance on continuous closed loop
                waveWidth = 0.085; // Natural ~8.5% body envelope (~4 LEDs on fairy strand, ~45 pixels on panel)
            } else {
                const sm = getSpatialMetrics();
                const headX = (dir === -1) ? (1.0 - waveCycle) : waveCycle;
                const ledX = (sm && sm.normX && sm.normX[index] !== undefined) ? sm.normX[index] : (index / Math.max(1, totalLeds));
                dist = Math.abs(ledX - headX);
                waveWidth = 0.14;
            }

            if (dist < waveWidth) {"""

if old_traveling_wave in text:
    text = text.replace(old_traveling_wave, new_traveling_wave, 1)
    print("Updated traveling_wave with slower fairy pacing!")
else:
    print("Warning: old_traveling_wave not matched")

# 3. Update chase
old_chase = """        case 'chase': {
            const sm = getSpatialMetrics();
            const effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                : ((dir === -1) ? (totalLeds - 1 - index) : index);
            const head = (normTime * 0.6) % totalLeds;
            const dist = Math.abs(effRank - head);
            const fade = Math.max(0, 1 - (dist / 8));
            const intensity = 0.15 + 0.85 * fade;
            if (effHasColor) {
                r = Math.floor(effC.r * intensity);
                g = Math.floor(effC.g * intensity);
                b = Math.floor(effC.b * intensity);
            } else {
                const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * intensity);
                r = rgb.r; g = rgb.g; b = rgb.b;
            }
            break;
        }"""

new_chase = """        case 'chase': {
            if (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume') {
                const cycleMs = Math.max(1200, beatMs * 2.5);
                const progress = (timeMs % cycleMs) / cycleMs;
                const head = (dir === -1) ? (1.0 - progress) : progress;
                const ledCoord = getCostumeNormalizedLoopCoord(index);
                const directDist = Math.abs(ledCoord - head);
                const circDist = Math.min(directDist, 1.0 - directDist);
                const chaseWidth = 0.07;
                const fade = Math.max(0, 1.0 - (circDist / chaseWidth));
                const intensity = 0.15 + 0.85 * fade;
                if (effHasColor) {
                    r = Math.floor(effC.r * intensity);
                    g = Math.floor(effC.g * intensity);
                    b = Math.floor(effC.b * intensity);
                } else {
                    const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * intensity);
                    r = rgb.r; g = rgb.g; b = rgb.b;
                }
            } else {
                const sm = getSpatialMetrics();
                const effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                    ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                    : ((dir === -1) ? (totalLeds - 1 - index) : index);
                const head = (normTime * 0.6) % totalLeds;
                const dist = Math.abs(effRank - head);
                const fade = Math.max(0, 1 - (dist / 8));
                const intensity = 0.15 + 0.85 * fade;
                if (effHasColor) {
                    r = Math.floor(effC.r * intensity);
                    g = Math.floor(effC.g * intensity);
                    b = Math.floor(effC.b * intensity);
                } else {
                    const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * intensity);
                    r = rgb.r; g = rgb.g; b = rgb.b;
                }
            }
            break;
        }"""

if old_chase in text:
    text = text.replace(old_chase, new_chase, 1)
    print("Updated chase with slower fairy pacing!")
else:
    print("Warning: old_chase not matched")

# 4. Update comet
old_comet = """        case 'comet': {
            const sm = getSpatialMetrics();
            const effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                : ((dir === -1) ? (totalLeds - 1 - index) : index);
            const cometPassMs = Math.max(900, beatMs * 1.5);
            const head = (((timeMs / cometPassMs) * totalLeds) % totalLeds + totalLeds) % totalLeds;
            const tailLen = Math.max(12, totalLeds * 0.22);
            let dist = head - effRank;
            if (dist < 0) dist += totalLeds;
            if (dist < tailLen) {
                const fade = Math.exp(-dist * (2.8 / tailLen));
                const effIntensity = 0.08 + 0.92 * fade;
                if (effHasColor) {
                    r = Math.floor(effC.r * effIntensity);
                    g = Math.floor(effC.g * effIntensity);
                    b = Math.floor(effC.b * effIntensity);
                } else {
                    const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * effIntensity);
                    r = rgb.r; g = rgb.g; b = rgb.b;
                }
                if (dist < 1.2) {
                    r = Math.min(255, r + 110);
                    g = Math.min(255, g + 110);
                    b = Math.min(255, b + 110);
                }
                brightness = 1.0;
            } else {
                if (effHasColor) {
                    r = Math.floor(effC.r * 0.08); g = Math.floor(effC.g * 0.08); b = Math.floor(effC.b * 0.08);
                } else {
                    r = 15; g = 15; b = 15;
                }
                brightness = 0.2;
            }
            break;
        }"""

new_comet = """        case 'comet': {
            if (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume') {
                const cometPassMs = Math.max(1400, beatMs * 2.5);
                const progress = (timeMs % cometPassMs) / cometPassMs;
                const head = (dir === -1) ? (1.0 - progress) : progress;
                const ledCoord = getCostumeNormalizedLoopCoord(index);
                let diff = (dir === -1) ? (ledCoord - head) : (head - ledCoord);
                if (diff < 0) diff += 1.0;
                const tailSpan = 0.22; // 22% of loop duration tail
                if (diff < tailSpan) {
                    const fade = Math.exp(-diff * (3.0 / tailSpan));
                    const effIntensity = 0.08 + 0.92 * fade;
                    if (effHasColor) {
                        r = Math.floor(effC.r * effIntensity);
                        g = Math.floor(effC.g * effIntensity);
                        b = Math.floor(effC.b * effIntensity);
                    } else {
                        const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * effIntensity);
                        r = rgb.r; g = rgb.g; b = rgb.b;
                    }
                    if (diff < 0.02) {
                        r = Math.min(255, r + 110);
                        g = Math.min(255, g + 110);
                        b = Math.min(255, b + 110);
                    }
                    brightness = 1.0;
                } else {
                    if (effHasColor) {
                        r = Math.floor(effC.r * 0.08); g = Math.floor(effC.g * 0.08); b = Math.floor(effC.b * 0.08);
                    } else {
                        r = 15; g = 15; b = 15;
                    }
                    brightness = 0.2;
                }
            } else {
                const sm = getSpatialMetrics();
                const effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                    ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                    : ((dir === -1) ? (totalLeds - 1 - index) : index);
                const cometPassMs = Math.max(900, beatMs * 1.5);
                const head = (((timeMs / cometPassMs) * totalLeds) % totalLeds + totalLeds) % totalLeds;
                const tailLen = Math.max(12, totalLeds * 0.22);
                let dist = head - effRank;
                if (dist < 0) dist += totalLeds;
                if (dist < tailLen) {
                    const fade = Math.exp(-dist * (2.8 / tailLen));
                    const effIntensity = 0.08 + 0.92 * fade;
                    if (effHasColor) {
                        r = Math.floor(effC.r * effIntensity);
                        g = Math.floor(effC.g * effIntensity);
                        b = Math.floor(effC.b * effIntensity);
                    } else {
                        const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * effIntensity);
                        r = rgb.r; g = rgb.g; b = rgb.b;
                    }
                    if (dist < 1.2) {
                        r = Math.min(255, r + 110);
                        g = Math.min(255, g + 110);
                        b = Math.min(255, b + 110);
                    }
                    brightness = 1.0;
                } else {
                    if (effHasColor) {
                        r = Math.floor(effC.r * 0.08); g = Math.floor(effC.g * 0.08); b = Math.floor(effC.b * 0.08);
                    } else {
                        r = 15; g = 15; b = 15;
                    }
                    brightness = 0.2;
                }
            }
            break;
        }"""

if old_comet in text:
    text = text.replace(old_comet, new_comet, 1)
    print("Updated comet with slower fairy pacing!")
else:
    print("Warning: old_comet not matched")

# 5. Update scanner
old_scanner = """        case 'scanner': {
            const sm = getSpatialMetrics();
            const cycle = (normTime / 2.0) % 2.0;
            let headX = cycle <= 1.0 ? cycle : (2.0 - cycle);
            if (dir === -1) headX = 1.0 - headX;
            const ledX = (sm && sm.normX && sm.normX[index] !== undefined)
                ? sm.normX[index]
                : (index / Math.max(1, totalLeds - 1));
            const dist = Math.abs(ledX - headX);
            const sigma = 0.09;
            const wake = Math.exp(-(dist * dist) / (2 * sigma * sigma));
            const effIntensity = 0.10 + 0.90 * wake;
            if (effHasColor) {
                r = Math.floor(effC.r * effIntensity);
                g = Math.floor(effC.g * effIntensity);
                b = Math.floor(effC.b * effIntensity);
            } else {
                const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * effIntensity);
                r = rgb.r; g = rgb.g; b = rgb.b;
            }
            if (dist < 0.05) {
                r = Math.min(255, r + 80);
                g = Math.min(255, g + 80);
                b = Math.min(255, b + 80);
            }
            brightness = 1.0;
            break;
        }"""

new_scanner = """        case 'scanner': {
            if (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume') {
                const cycle = (normTime / 2.0) % 2.0;
                let head = cycle <= 1.0 ? cycle : (2.0 - cycle);
                if (dir === -1) head = 1.0 - head;
                const ledCoord = getCostumeNormalizedLoopCoord(index);
                const dist = Math.abs(ledCoord - head);
                const sigma = 0.055;
                const wake = Math.exp(-(dist * dist) / (2 * sigma * sigma));
                const effIntensity = 0.10 + 0.90 * wake;
                if (effHasColor) {
                    r = Math.floor(effC.r * effIntensity);
                    g = Math.floor(effC.g * effIntensity);
                    b = Math.floor(effC.b * effIntensity);
                } else {
                    const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * effIntensity);
                    r = rgb.r; g = rgb.g; b = rgb.b;
                }
                if (dist < 0.025) {
                    r = Math.min(255, r + 80);
                    g = Math.min(255, g + 80);
                    b = Math.min(255, b + 80);
                }
                brightness = 1.0;
            } else {
                const sm = getSpatialMetrics();
                const cycle = (normTime / 2.0) % 2.0;
                let headX = cycle <= 1.0 ? cycle : (2.0 - cycle);
                if (dir === -1) headX = 1.0 - headX;
                const ledX = (sm && sm.normX && sm.normX[index] !== undefined)
                    ? sm.normX[index]
                    : (index / Math.max(1, totalLeds - 1));
                const dist = Math.abs(ledX - headX);
                const sigma = 0.09;
                const wake = Math.exp(-(dist * dist) / (2 * sigma * sigma));
                const effIntensity = 0.10 + 0.90 * wake;
                if (effHasColor) {
                    r = Math.floor(effC.r * effIntensity);
                    g = Math.floor(effC.g * effIntensity);
                    b = Math.floor(effC.b * effIntensity);
                } else {
                    const rgb = hslToRgb(baseH / 360, 0.95, 0.50 * effIntensity);
                    r = rgb.r; g = rgb.g; b = rgb.b;
                }
                if (dist < 0.05) {
                    r = Math.min(255, r + 80);
                    g = Math.min(255, g + 80);
                    b = Math.min(255, b + 80);
                }
                brightness = 1.0;
            }
            break;
        }"""

if old_scanner in text:
    text = text.replace(old_scanner, new_scanner, 1)
    print("Updated scanner with slower fairy pacing!")
else:
    print("Warning: old_scanner not matched")

# 6. Update rainbow_cycle
old_rainbow = """        case 'rainbow_cycle': {
            if (effHasColor) {
                const sm = getSpatialMetrics();
                const spatialPos = (sm && sm.normX && sm.normX[index] !== undefined)
                    ? (sm.normX[index] * 0.7 + sm.normY[index] * 0.3)
                    : (index / Math.max(1, totalLeds));"""

new_rainbow = """        case 'rainbow_cycle': {
            if (effHasColor) {
                const sm = getSpatialMetrics();
                const spatialPos = (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume')
                    ? getCostumeNormalizedLoopCoord(index)
                    : ((sm && sm.normX && sm.normX[index] !== undefined)
                        ? (sm.normX[index] * 0.7 + sm.normY[index] * 0.3)
                        : (index / Math.max(1, totalLeds)));"""

old_rainbow_else = """            } else {
                const sm = getSpatialMetrics();
                const spatialPos = (sm && sm.normX && sm.normX[index] !== undefined)
                    ? (sm.normX[index] * 0.7 + sm.normY[index] * 0.3)
                    : (index / Math.max(1, totalLeds));"""

new_rainbow_else = """            } else {
                const sm = getSpatialMetrics();
                const spatialPos = (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume')
                    ? getCostumeNormalizedLoopCoord(index)
                    : ((sm && sm.normX && sm.normX[index] !== undefined)
                        ? (sm.normX[index] * 0.7 + sm.normY[index] * 0.3)
                        : (index / Math.max(1, totalLeds)));"""

if old_rainbow in text and old_rainbow_else in text:
    text = text.replace(old_rainbow, new_rainbow, 1)
    text = text.replace(old_rainbow_else, new_rainbow_else, 1)
    print("Updated rainbow_cycle with slower fairy pacing!")
else:
    print("Warning: old_rainbow or old_rainbow_else not matched")

# 7. Update color_wipe
old_wipe = """        case 'color_wipe': {
            const totalCycleMs = beatMs * 4;
            const progress = (timeMs % totalCycleMs) / totalCycleMs;
            const sm = getSpatialMetrics();
            const effRank = (sm && sm.rankXLeftRight && sm.rankXLeftRight[index] !== undefined)
                ? sm.rankXLeftRight[index] / Math.max(1, totalLeds - 1)
                : index / Math.max(1, totalLeds - 1);"""

new_wipe = """        case 'color_wipe': {
            const totalCycleMs = beatMs * 4;
            const progress = (timeMs % totalCycleMs) / totalCycleMs;
            const sm = getSpatialMetrics();
            const effRank = (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume')
                ? getCostumeNormalizedLoopCoord(index)
                : ((sm && sm.rankXLeftRight && sm.rankXLeftRight[index] !== undefined)
                    ? sm.rankXLeftRight[index] / Math.max(1, totalLeds - 1)
                    : index / Math.max(1, totalLeds - 1));"""

if old_wipe in text:
    text = text.replace(old_wipe, new_wipe, 1)
    print("Updated color_wipe with slower fairy pacing!")
else:
    print("Warning: old_wipe not matched")

# 8. Update write_on_off
old_write = """        case 'write_on_off': {
            const totalCycleMs = beatMs * 4;
            const progress = (timeMs % totalCycleMs) / totalCycleMs;
            const sm = getSpatialMetrics();
            const effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                : ((dir === -1) ? (totalLeds - 1 - index) : index);"""

new_write = """        case 'write_on_off': {
            const totalCycleMs = beatMs * 4;
            const progress = (timeMs % totalCycleMs) / totalCycleMs;
            const sm = getSpatialMetrics();
            const effRank = (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume')
                ? (getCostumeNormalizedLoopCoord(index) * totalLeds)
                : ((sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                    ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                    : ((dir === -1) ? (totalLeds - 1 - index) : index));"""

if old_write in text:
    text = text.replace(old_write, new_write, 1)
    print("Updated write_on_off with slower fairy pacing!")
else:
    print("Warning: old_write not matched")

with open('simulator/app.js', 'w', encoding='utf-8') as f:
    f.write(text)

print("Saved updated app.js!")
