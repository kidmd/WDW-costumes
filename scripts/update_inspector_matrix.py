with open('simulator/app.js', 'r', encoding='utf-8') as f:
    lines = f.readlines()

target_start = None
target_end = None
for i in range(9140, 9170):
    if lines[i].strip() == 'if (badge) {':
        target_start = i
    if target_start is not None and lines[i].strip() == 'const col = selectedMatrixCell.color || { r: 0, g: 255, b: 136 };':
        target_end = i
        break

if target_start is not None and target_end is not None:
    replacement = [
        "        const isFull = (typeof currentHardwareMode !== 'undefined' && currentHardwareMode === 'full_costume');\n",
        "        const absOffset = (isFull && typeof isBackShirtView !== 'undefined' && isBackShirtView) ? 281 : 0;\n",
        "        const absIdx = selectedMatrixCell.matrixIdx + 1 + absOffset;\n",
        "        const viewLabel = (typeof isBackShirtView !== 'undefined' && isBackShirtView) ? 'Back' : 'Front';\n",
        "\n",
        "        if (badge) {\n",
        "            const roleEmoji = role === 'window' ? '🔆' : (role === 'backlight' ? '✨' : '⬛');\n",
        "            badge.textContent = isFull\n",
        "                ? `${roleEmoji} Matrix [R${selectedMatrixCell.row + 1}, C${selectedMatrixCell.col + 1}] (#${absIdx} on ${viewLabel})`\n",
        "                : `${roleEmoji} Matrix [R${selectedMatrixCell.row + 1}, C${selectedMatrixCell.col + 1}] (#${selectedMatrixCell.matrixIdx + 1})`;\n",
        "            badge.style.background = role === 'window' ? '#ffc107' : (role === 'backlight' ? '#38bdf8' : '#30363d');\n",
        "            badge.style.color = role === 'dark' ? '#f0f6fc' : '#000000';\n",
        "        }\n",
        "\n",
        "        if (groupBadge) {\n",
        "            groupBadge.textContent = isFull ? `1 Matrix Cell Selected (${viewLabel} Badge)` : '1 Matrix Cell Selected';\n",
        "        }\n",
        "\n",
        "        if (numInput) {\n",
        "            numInput.value = isFull ? absIdx : (selectedMatrixCell.matrixIdx + 1);\n",
        "            numInput.min = 1;\n",
        "            numInput.max = isFull ? 562 : 256;\n",
        "        }\n",
        "\n",
        "        const coordsEl = document.getElementById('inspectorCoordsText');\n",
        "        if (coordsEl) {\n",
        "            coordsEl.textContent = isFull\n",
        "                ? `Costume LED #${absIdx} (${viewLabel} Panel) • Matrix Cell [R${selectedMatrixCell.row + 1}, C${selectedMatrixCell.col + 1}] (#${selectedMatrixCell.matrixIdx + 1})`\n",
        "                : `Row: ${selectedMatrixCell.row + 1} | Col: ${selectedMatrixCell.col + 1} • Plate: (${selectedMatrixCell.plateX.toFixed(1)}mm, ${selectedMatrixCell.plateY.toFixed(1)}mm)`;\n",
        "        }\n",
        "\n"
    ]
    lines = lines[:target_start] + replacement + lines[target_end:]
    with open('simulator/app.js', 'w', encoding='utf-8') as f:
        f.writelines(lines)
    print('Updated inspector matrix block successfully!')
else:
    print('Could not find target lines:', target_start, target_end)
