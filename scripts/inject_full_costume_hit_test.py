# Script to wire hit testing and animation for 562-LED costume
with open('simulator/app.js', 'r', encoding='utf-8') as f:
    code = f.read()

# 1. Hover Hit-Test Injection:
old_hover_str = """    // Hover detection
    let found = null;
    for (let i = 0; i < leds.length; i++) {"""

new_hover_str = """    // Hover detection
    let found = null;
    if (currentHardwareMode === 'full_costume' && fullCostumeFairyNodes) {
        const curView = isBackShirtView ? 'back' : 'front';
        const hitRadius = Math.max(12, Math.min(24, 12 * zoomScale));
        for (const node of fullCostumeFairyNodes) {
            if (node.view !== curView) continue;
            const pt = normToCanvas(node);
            const screenX = pt.x * zoomScale + panX;
            const screenY = pt.y * zoomScale + panY;
            if (Math.hypot(mx - screenX, my - screenY) <= hitRadius) {
                found = node.index;
                break;
            }
        }
    }
    if (found === null) {
        for (let i = 0; i < leds.length; i++) {"""

if old_hover_str in code:
    code = code.replace(old_hover_str, new_hover_str, 1)
    # Close the if (found === null) block right after the loop
    old_hover_end = """        if (dist <= hitRadius) {
            found = i;
            break;
        }
    }
    hoveredLed = found;"""
    new_hover_end = """        if (dist <= hitRadius) {
            found = i;
            break;
        }
    }
    }
    hoveredLed = found;"""
    code = code.replace(old_hover_end, new_hover_end, 1)
    print("Updated hover hit-test for fairy lights")

# 2. Click Hit-Test Injection:
old_click_str = """    // Left-click: Screen space hit test
    let clickedIdx = -1;
    for (let i = 0; i < leds.length; i++) {"""

new_click_str = """    // Left-click: Screen space hit test
    let clickedIdx = -1;
    if (currentHardwareMode === 'full_costume' && fullCostumeFairyNodes) {
        const curView = isBackShirtView ? 'back' : 'front';
        const hitRadius = Math.max(14, Math.min(28, 14 * zoomScale));
        for (const node of fullCostumeFairyNodes) {
            if (node.view !== curView) continue;
            const pt = normToCanvas(node);
            const screenX = pt.x * zoomScale + panX;
            const screenY = pt.y * zoomScale + panY;
            if (Math.hypot(mx - screenX, my - screenY) <= hitRadius) {
                clickedIdx = node.index;
                break;
            }
        }
    }
    if (clickedIdx === -1) {
        for (let i = 0; i < leds.length; i++) {"""

if old_click_str in code:
    code = code.replace(old_click_str, new_click_str, 1)
    old_click_end = """        if (dist <= hitRadius) {
            clickedIdx = i;
            break;
        }
    }

    if (clickedIdx !== -1) {"""
    new_click_end = """        if (dist <= hitRadius) {
            clickedIdx = i;
            break;
        }
    }
    }

    if (clickedIdx !== -1) {"""
    code = code.replace(old_click_end, new_click_end, 1)
    print("Updated click hit-test for fairy lights")

with open('simulator/app.js', 'w', encoding='utf-8') as f:
    f.write(code)
print("Finished injecting hit testing into simulator/app.js")
