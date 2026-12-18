# Script to implement 562-LED Full Costume Engine in simulator/app.js
import re

with open('simulator/app.js', 'r', encoding='utf-8') as f:
    code = f.read()

# 1. Add global state for isBackShirtView
if 'let isBackShirtView = false;' not in code:
    code = "let isBackShirtView = false;\n" + code
    print("Added isBackShirtView state")

# 2. Add full costume fairy light layout and rendering module
fairy_module = """
// ============================================================================
// 🏰 562-LED FULL COSTUME MODULE: DUAL 16×16 PANELS + 50 FAIRY LIGHTS LOOP
// Architecture:
//  - LEDs 0..255:   Front 16×16 Matrix Panel (Chest Badge)
//  - LEDs 256..280: Wearer's Right Fairy Strand (12 Front + 13 Back)
//  - LEDs 281..536: Back 16×16 Matrix Panel (Back Badge)
//  - LEDs 537..561: Wearer's Left Fairy Strand (13 Back + 12 Front)
// Total = 562 Addressable LEDs in a continuous closed 360° electrical loop!
// ============================================================================

let fullCostumeFairyNodes = null;

function getBezierPoint(p0, p1, p2, p3, t) {
    const omt = 1.0 - t;
    const x = omt * omt * omt * p0.x + 3 * omt * omt * t * p1.x + 3 * omt * t * t * p2.x + t * t * t * p3.x;
    const y = omt * omt * omt * p0.y + 3 * omt * omt * t * p1.y + 3 * omt * t * t * p2.y + t * t * t * p3.y;
    return { x: Math.round(x * 10000) / 10000, y: Math.round(y * 10000) / 10000 };
}

function computeFullCostumeFairyLayout() {
    const nodes = [];
    
    // Smooth Anatomical Guide Curves (Normalized Shirt Coordinates 0..1)
    // 1. Lower sweeping curve from bottom center of panel to lower ribs:
    const pCurve0 = { x: 0.50, y: 0.530 };
    const pCurve1 = { x: 0.36, y: 0.575 };
    const pCurve2 = { x: 0.23, y: 0.565 };
    const pCurve3 = { x: 0.21, y: 0.490 };

    // 2. Ribcage ascent curve to upper chest:
    const pRib0 = { x: 0.21, y: 0.490 };
    const pRib1 = { x: 0.20, y: 0.420 };
    const pRib2 = { x: 0.20, y: 0.350 };
    const pRib3 = { x: 0.21, y: 0.280 };

    // --- STRAND 1: WEARER'S RIGHT SIDE (LEDs 256 to 280, 25 LEDs) ---
    // A. Front Right Ribs (11 Zig-Zag LEDs: 256..266)
    const laneCycle = [-0.018, 0.0, 0.018, 0.0];
    for (let i = 0; i < 11; i++) {
        const t = i / 10.0;
        let basePt = (t <= 0.4) 
            ? getBezierPoint(pCurve0, pCurve1, pCurve2, pCurve3, t / 0.4)
            : getBezierPoint(pRib0, pRib1, pRib2, pRib3, (t - 0.4) / 0.6);
        const offset = laneCycle[i % 4];
        nodes.push({
            index: 256 + i,
            x: Math.round((basePt.x + offset) * 10000) / 10000,
            y: basePt.y,
            view: 'front',
            side: 'right',
            label: `Right Ribs Front #${256 + i}`,
            isZigzag: true
        });
    }

    // B. Front Right Shoulder (Single LED 267 with 10cm wire gap)
    nodes.push({
        index: 267,
        x: 0.195,
        y: 0.175,
        view: 'front',
        side: 'right',
        label: `Right Shoulder Front #267`,
        isZigzag: false
    });

    // C. Back Right Shoulder (Single LED 268 with 10cm bridge over shoulder apex)
    nodes.push({
        index: 268,
        x: 0.805, // Mirrored X on back view
        y: 0.175,
        view: 'back',
        side: 'right',
        label: `Right Shoulder Back #268`,
        isZigzag: false
    });

    // D. Back Right Ribs (12 Zig-Zag LEDs: 269..280 descending to back panel)
    for (let i = 0; i < 12; i++) {
        const t = 1.0 - (i / 11.0);
        let basePt = (t >= 0.6)
            ? getBezierPoint(pRib0, pRib1, pRib2, pRib3, (t - 0.6) / 0.4)
            : getBezierPoint(pCurve0, pCurve1, pCurve2, pCurve3, t / 0.6);
        const offset = laneCycle[i % 4];
        nodes.push({
            index: 269 + i,
            x: Math.round(((1.0 - basePt.x) - offset) * 10000) / 10000,
            y: basePt.y,
            view: 'back',
            side: 'right',
            label: `Right Ribs Back #${269 + i}`,
            isZigzag: true
        });
    }

    // --- STRAND 2: WEARER'S LEFT SIDE (LEDs 537 to 561, 25 LEDs) ---
    // A. Back Left Ribs (12 Zig-Zag LEDs: 537..548 ascending from back panel)
    for (let i = 0; i < 12; i++) {
        const t = i / 11.0;
        let basePt = (t <= 0.4)
            ? getBezierPoint(pCurve0, pCurve1, pCurve2, pCurve3, t / 0.4)
            : getBezierPoint(pRib0, pRib1, pRib2, pRib3, (t - 0.4) / 0.6);
        const offset = laneCycle[i % 4];
        nodes.push({
            index: 537 + i,
            x: Math.round((basePt.x + offset) * 10000) / 10000,
            y: basePt.y,
            view: 'back',
            side: 'left',
            label: `Left Ribs Back #${537 + i}`,
            isZigzag: true
        });
    }

    // B. Back Left Shoulder (Single LED 549 with 10cm wire gap)
    nodes.push({
        index: 549,
        x: 0.195,
        y: 0.175,
        view: 'back',
        side: 'left',
        label: `Left Shoulder Back #549`,
        isZigzag: false
    });

    // C. Front Left Shoulder (Single LED 550 over apex)
    nodes.push({
        index: 550,
        x: 0.805,
        y: 0.175,
        view: 'front',
        side: 'left',
        label: `Left Shoulder Front #550`,
        isZigzag: false
    });

    // D. Front Left Ribs (11 Zig-Zag LEDs: 551..561 descending to front panel)
    for (let i = 0; i < 11; i++) {
        const t = 1.0 - (i / 10.0);
        let basePt = (t >= 0.6)
            ? getBezierPoint(pRib0, pRib1, pRib2, pRib3, (t - 0.6) / 0.4)
            : getBezierPoint(pCurve0, pCurve1, pCurve2, pCurve3, t / 0.6);
        const offset = laneCycle[i % 4];
        nodes.push({
            index: 551 + i,
            x: Math.round(((1.0 - basePt.x) - offset) * 10000) / 10000,
            y: basePt.y,
            view: 'front',
            side: 'left',
            label: `Left Ribs Front #${551 + i}`,
            isZigzag: true
        });
    }

    fullCostumeFairyNodes = nodes;
    return nodes;
}

function toggleFrontBackShirtView() {
    isBackShirtView = !isBackShirtView;
    const btn = document.getElementById('viewFlipBtn');
    if (btn) {
        btn.textContent = isBackShirtView ? "🔄 Back View" : "🔄 Front View";
        btn.style.color = isBackShirtView ? "#a855f7" : "#38bdf8";
        btn.style.borderColor = isBackShirtView ? "rgba(168, 85, 247, 0.6)" : "rgba(56, 189, 248, 0.4)";
    }
    
    // Update watermark text
    const watermark = document.getElementById('canvasWatermarkText');
    if (watermark) {
        const currentTitle = watermark.textContent.replace(/ \\[FRONT\\]| \\[BACK\\]/g, '');
        watermark.textContent = `${currentTitle} [${isBackShirtView ? 'BACK' : 'FRONT'}]`;
    }

    if (typeof markSingleShirtDirty === 'function') markSingleShirtDirty();
    if (typeof draw === 'function') draw();
    showToast(isBackShirtView ? "🔄 Flipped to Back Shirt View" : "🔄 Flipped to Front Shirt View");
}
window.toggleFrontBackShirtView = toggleFrontBackShirtView;

function drawFullCostumeFairyOverlay(ctx, s, timeMs, isBack) {
    if (!fullCostumeFairyNodes) computeFullCostumeFairyLayout();
    const currentViewKey = isBack ? 'back' : 'front';
    const activeNodes = fullCostumeFairyNodes.filter(n => n.view === currentViewKey);
    
    ctx.save();

    // 1. Draw Physical Wire Traces (Accordion Zig-Zag and Sweeping Bridges)
    ctx.beginPath();
    ctx.strokeStyle = 'rgba(255, 255, 255, 0.22)';
    ctx.lineWidth = 1.6;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';

    // Group into continuous strand paths
    const rightStrand = activeNodes.filter(n => n.side === 'right');
    const leftStrand = activeNodes.filter(n => n.side === 'left');

    function drawWirePath(strand, isRight) {
        if (!strand || strand.length === 0) return;
        ctx.beginPath();
        // Start from bottom center junction under panel
        const bottomJunction = normToCanvas({ x: 0.50, y: 0.535 });
        ctx.moveTo(bottomJunction.x, bottomJunction.y);
        
        for (let i = 0; i < strand.length; i++) {
            const pt = normToCanvas(strand[i]);
            ctx.lineTo(pt.x, pt.y);
        }
        
        // Lead wire curving over the shoulder apex
        const apexX = isRight ? (isBack ? 0.82 : 0.18) : (isBack ? 0.18 : 0.82);
        const apexPt = normToCanvas({ x: apexX, y: 0.14 });
        ctx.lineTo(apexPt.x, apexPt.y);
        ctx.stroke();
    }

    drawWirePath(rightStrand, true);
    drawWirePath(leftStrand, false);

    // 2. Render Fairy Light Pixels with Live Animated Lighting & Hover
    activeNodes.forEach(node => {
        const pt = normToCanvas(node);
        const idx = node.index;
        
        // Compute animation color (Supports 360° Traveling Wave & Independent Accents)
        let col = { r: 255, g: 214, b: 110 }; // Warm white parade baseline default
        
        // Timeline or Global Wave Evaluation
        if (typeof computeLedColor === 'function') {
            col = computeLedColor(idx, 562, timeMs);
        }

        const isHover = (hoveredLed === idx);
        const isSel = (selectedLed === idx || (selectedLeds && selectedLeds.has(idx)));

        // Halo bloom glow
        const glowRadius = isHover ? 12 : 7;
        const grad = ctx.createRadialGradient(pt.x, pt.y, 1.5, pt.x, pt.y, glowRadius);
        grad.addColorStop(0, `rgba(${col.r}, ${col.g}, ${col.b}, 0.95)`);
        grad.addColorStop(0.5, `rgba(${col.r}, ${col.g}, ${col.b}, 0.35)`);
        grad.addColorStop(1, `rgba(${col.r}, ${col.g}, ${col.b}, 0.0)`);
        
        ctx.beginPath();
        ctx.arc(pt.x, pt.y, glowRadius, 0, Math.PI * 2);
        ctx.fillStyle = grad;
        ctx.fill();

        // Pebble fairy bulb core
        ctx.beginPath();
        ctx.arc(pt.x, pt.y, isHover ? 4.0 : 2.8, 0, Math.PI * 2);
        ctx.fillStyle = `rgb(${col.r}, ${col.g}, ${col.b})`;
        ctx.shadowColor = `rgba(${col.r}, ${col.g}, ${col.b}, 0.9)`;
        ctx.shadowBlur = 6;
        ctx.fill();
        ctx.shadowBlur = 0;

        ctx.strokeStyle = isSel ? '#00ffff' : (isHover ? '#ffffff' : 'rgba(0, 0, 0, 0.7)');
        ctx.lineWidth = isSel ? 2.0 : 1.0;
        ctx.stroke();

        // Index tag when zoomed or selected
        if (isSel || isHover || (typeof zoomScale !== 'undefined' && zoomScale >= 1.6)) {
            ctx.font = 'bold 8px monospace';
            ctx.fillStyle = isSel ? '#00ffff' : '#ffffff';
            ctx.textAlign = 'center';
            ctx.fillText(`#${idx + 1}`, pt.x, pt.y - 7);
        }
    });

    ctx.restore();
}
window.drawFullCostumeFairyOverlay = drawFullCostumeFairyOverlay;
"""

# Append fairy module before the exports or at the end
code += "\n" + fairy_module
print("Appended fairy module")

# 3. Update setHardwareArchitectureMode to support 'full_costume'
old_func = re.search(r'function setHardwareArchitectureMode\([^)]*\)\s*\{.*?showToast\(isMatrix[^;]*;', code, re.DOTALL)
if old_func:
    new_func = """function setHardwareArchitectureMode(mode, savePref = true) {
    if (mode !== 'matrix16' && mode !== 'legacy' && mode !== 'full_costume') mode = 'full_costume';
    currentHardwareMode = mode;
    if (savePref) {
        try {
            localStorage.setItem('msep_hardware_architecture', mode);
        } catch (e) {}
    }

    const isMatrix = (mode === 'matrix16' || mode === 'full_costume');
    const isFullCostume = (mode === 'full_costume');
    btfMatrix16x16Active = isMatrix;

    // Update body CSS class
    if (document.body) {
        document.body.classList.remove('hw-mode-matrix16', 'hw-mode-legacy', 'hw-mode-full-costume');
        if (isFullCostume) {
            document.body.classList.add('hw-mode-full-costume', 'hw-mode-matrix16');
        } else if (isMatrix) {
            document.body.classList.add('hw-mode-matrix16');
        } else {
            document.body.classList.add('hw-mode-legacy');
        }
    }

    // Update header switcher buttons
    const fullCostumeBtn = document.getElementById('hwModeFullCostumeBtn');
    const matrixBtn = document.getElementById('hwModeMatrix16Btn');
    const legacyBtn = document.getElementById('hwModeLegacyBtn');
    if (fullCostumeBtn) fullCostumeBtn.classList.toggle('active', isFullCostume);
    if (matrixBtn) matrixBtn.classList.toggle('active', mode === 'matrix16');
    if (legacyBtn) legacyBtn.classList.toggle('active', mode === 'legacy');

    // Keep internal toggle element in sync
    const matToggle = document.getElementById('btfMatrix16x16Toggle');
    const matCard = document.getElementById('btfMatrix16x16OptionsCard');
    if (matToggle) matToggle.checked = isMatrix;
    if (matCard) matCard.style.display = isMatrix ? 'block' : 'none';

    // Set 3D modal display mode
    tpuDisplayMode = isMatrix ? 'matrix16' : 'tray';

    if (isMatrix) {
        if (typeof setGraphicDisplayVersion === 'function') {
            setGraphicDisplayVersion('standard');
        }
        if (typeof btfStripPreviewActive !== 'undefined' && btfStripPreviewActive) {
            btfStripPreviewActive = false;
            const stripTog = document.getElementById('btfStripPreviewToggle');
            const stripCard = document.getElementById('btfStripOptionsCard');
            if (stripTog) stripTog.checked = false;
            if (stripCard) stripCard.style.display = 'none';
        }
        computeBtfMatrix16x16Layout();
    }
    if (isFullCostume) {
        computeFullCostumeFairyLayout();
    }

    if (typeof markSingleShirtDirty === 'function') markSingleShirtDirty();
    if (typeof draw === 'function') draw();
    if (typeof updateBtfMatrix16x16TelemetryUI === 'function') updateBtfMatrix16x16TelemetryUI();

    showToast(isFullCostume 
        ? "✨ Switched to Full Costume Architecture (562 LEDs: Dual 16×16 Panels + 50 Fairy Lights Loop)"
        : (isMatrix 
            ? "🔲 Switched to 16×16 Matrix Architecture (256 LEDs • 176×176mm Plate)"
            : "🧵 Switched to Legacy Fairy Light & Pocket Architecture"));"""
    code = code[:old_func.start()] + new_func + code[old_func.end():]
    print("Updated setHardwareArchitectureMode")

# 4. Update renderSingleShirtView to handle isBackShirtView and drawFullCostumeFairyOverlay
# In renderSingleShirtView:
old_render_bib = "drawPetesDragon(ctx, s);\n    drawRaceBib(ctx, s);"
new_render_bib = """drawPetesDragon(ctx, s);
    if (!isBackShirtView) {
        drawRaceBib(ctx, s);
    }"""
if old_render_bib in code:
    code = code.replace(old_render_bib, new_render_bib, 1)
    print("Guarded drawRaceBib with !isBackShirtView")

# In renderSingleShirtView title:
old_title = 'let shirtTitle = FLOAT_TITLES[currentGraphicType] || "MAIN STREET ELECTRICAL PARADE";'
new_title = """let shirtTitle = (FLOAT_TITLES[currentGraphicType] || "MAIN STREET ELECTRICAL PARADE") + (isBackShirtView ? " [BACK]" : " [FRONT]");"""
if old_title in code:
    code = code.replace(old_title, new_title, 1)
    print("Updated shirtTitle with FRONT/BACK tag")

# Draw fairy overlay in renderSingleShirtView:
old_overlay = "if (btfMatrix16x16Active) {\n        drawBtfMatrix16x16Overlay(ctx, s, timeMs);"
new_overlay = """if (btfMatrix16x16Active) {
        drawBtfMatrix16x16Overlay(ctx, s, timeMs);
        if (currentHardwareMode === 'full_costume') {
            drawFullCostumeFairyOverlay(ctx, s, timeMs, isBackShirtView);
        }"""
if old_overlay in code:
    code = code.replace(old_overlay, new_overlay, 1)
    print("Added drawFullCostumeFairyOverlay call")

# 5. Add 'F' hotkey for flipping view in the global keydown listener
old_keydown = "if (e.code === 'Space') {"
new_keydown = """if (e.key === 'f' || e.key === 'F') {
        if (!e.ctrlKey && !e.metaKey && !e.altKey) {
            e.preventDefault();
            toggleFrontBackShirtView();
            return;
        }
    }

    if (e.code === 'Space') {"""
if old_keydown in code and "toggleFrontBackShirtView();" not in code:
    code = code.replace(old_keydown, new_keydown, 1)
    print("Added F hotkey to global keydown listener")

with open('simulator/app.js', 'w', encoding='utf-8') as f:
    f.write(code)
print("Finished updating simulator/app.js successfully!")
