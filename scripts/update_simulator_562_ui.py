import re

with open('simulator/index.html', 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Update Hardware Architecture Switcher:
old_hw = re.search(r'<div class="hw-mode-switcher"[^>]*>.*?</div>', content, re.DOTALL)
if old_hw:
    new_hw = """<div class="hw-mode-switcher" title="Costume Hardware Architecture Mode">
                <button type="button" id="hwModeFullCostumeBtn" onclick="setHardwareArchitectureMode('full_costume')" class="hw-mode-btn active" style="border-color: #a855f7; color: #d8b4fe; font-weight: 700;" title="Full Production Standard: 562 LEDs (Front 16×16 + Right Fairy Loop + Back 16×16 + Left Fairy Loop)">
                    ✨ Full Costume (562 LEDs)
                </button>
                <button type="button" id="hwModeMatrix16Btn" onclick="setHardwareArchitectureMode('matrix16')" class="hw-mode-btn" title="Single 16×16 (256-LED) Flexible FPCB Matrix Plate">
                    🔲 16×16 Matrix
                </button>
                <button type="button" id="hwModeLegacyBtn" onclick="setHardwareArchitectureMode('legacy')" class="hw-mode-btn legacy" title="Legacy Prototype: Freeform Fairy Lights (200 LEDs)">
                    🧵 200 LEDs (Legacy)
                </button>
            </div>"""
    content = content[:old_hw.start()] + new_hw + content[old_hw.end():]
    print("Replaced hw-mode-switcher")

# 2. Add View Flip Button in Zoom Toolbar:
if 'id="viewFlipBtn"' not in content:
    target_zoom = '<span id="zoomLevelText" class="zoom-badge">100%</span>'
    flip_btn_html = """<span id="zoomLevelText" class="zoom-badge">100%</span>
                <span style="display: inline-block; width: 1px; height: 16px; background: var(--border-color); margin: 0 2px;"></span>
                <button id="viewFlipBtn" class="zoom-btn" onclick="toggleFrontBackShirtView()" title="Flip between Front and Back Shirt View (F key)" style="font-weight: 700; color: #38bdf8; border-color: rgba(56, 189, 248, 0.4);">🔄 Front View</button>"""
    content = content.replace(target_zoom, flip_btn_html, 1)
    print("Added viewFlipBtn")

with open('simulator/index.html', 'w', encoding='utf-8') as f:
    f.write(content)
print("Finished updating simulator/index.html")
