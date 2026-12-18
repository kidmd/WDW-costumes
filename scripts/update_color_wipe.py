with open('simulator/app.js', 'r', encoding='utf-8') as f:
    text = f.read()

old_color_wipe = """        case 'color_wipe': {
            const totalCycleMs = beatMs * 4;
            const progress = (timeMs % totalCycleMs) / totalCycleMs;
            const sm = getSpatialMetrics();
            const effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                : ((dir === -1) ? (totalLeds - 1 - index) : index);"""

new_color_wipe = """        case 'color_wipe': {
            const totalCycleMs = beatMs * 4;
            const progress = (timeMs % totalCycleMs) / totalCycleMs;
            let effRank;
            if (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume') {
                effRank = getCostumeNormalizedLoopCoord(index) * totalLeds;
                if (dir === -1) effRank = totalLeds - effRank;
            } else {
                const sm = getSpatialMetrics();
                effRank = (sm && sm.rankYBottomUp && sm.rankYBottomUp[index] !== undefined)
                    ? (dir === -1 ? sm.rankYTopDown[index] : sm.rankYBottomUp[index])
                    : ((dir === -1) ? (totalLeds - 1 - index) : index);
            }"""

if old_color_wipe in text:
    text = text.replace(old_color_wipe, new_color_wipe, 1)
    with open('simulator/app.js', 'w', encoding='utf-8') as f:
        f.write(text)
    print("Updated color_wipe in simulator/app.js successfully!")
else:
    print("Warning: old_color_wipe not matched")
