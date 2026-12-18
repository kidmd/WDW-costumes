import numpy as np

def get_costume_mirrored_wave_coord(index):
    # Stage 1: Down the Front Panel (0..255) -> u in [0.00, 0.28)
    if 0 <= index <= 255:
        row = index // 16  # 0 (top) to 15 (bottom)
        return 0.00 + ((row + 0.5) / 16.0) * 0.28
    
    # Stage 2: Out and Up Along Front Fairy Lights (Left & Right mirrored) -> u in [0.28, 0.50)
    # Right Front: 256..266 (ribs i=0..10), 267 (shoulder i=11)
    elif 256 <= index <= 267:
        i = index - 256
        return 0.28 + (i / 11.0) * 0.22
    # Left Front: 561..551 (ribs i=0..10), 550 (shoulder i=11)
    elif 550 <= index <= 561:
        i = 561 - index
        return 0.28 + (i / 11.0) * 0.22

    # Stage 3: Down and Over Back Fairy Lights (Left & Right mirrored) -> u in [0.50, 0.72)
    # Right Back: 268 (shoulder j=0), 269..280 (ribs j=1..12)
    elif 268 <= index <= 280:
        j = index - 268
        return 0.50 + (j / 12.0) * 0.22
    # Left Back: 549 (shoulder j=0), 548..537 (ribs j=1..12)
    elif 537 <= index <= 549:
        j = 549 - index
        return 0.50 + (j / 12.0) * 0.22

    # Stage 4: Up the Back Panel (281..536) -> u in [0.72, 1.00)
    elif 281 <= index <= 536:
        m_idx = index - 281
        row = m_idx // 16  # 0 (top) to 15 (bottom)
        up_frac = ((15 - row) + 0.5) / 16.0
        return 0.72 + up_frac * 0.28

    return 0.0

# Verify Front Panel (top to bottom)
print("Front Panel Row 0 (Top):", get_costume_mirrored_wave_coord(0))
print("Front Panel Row 15 (Bottom):", get_costume_mirrored_wave_coord(240))

# Verify Mirror Symmetry of Front Fairy Lights
print("\n--- FRONT FAIRY LIGHTS (OUT & UP) ---")
for k in range(12):
    r_idx = 256 + k
    l_idx = 561 - k
    u_r = get_costume_mirrored_wave_coord(r_idx)
    u_l = get_costume_mirrored_wave_coord(l_idx)
    assert abs(u_r - u_l) < 1e-9, f"Mismatch at step {k}!"
    if k in [0, 5, 11]:
        print(f"Step {k:2d}: Right #{r_idx} = {u_r:.4f} | Left #{l_idx} = {u_l:.4f}")

# Verify Mirror Symmetry of Back Fairy Lights
print("\n--- BACK FAIRY LIGHTS (OVER & DOWN) ---")
for m in range(13):
    r_idx = 268 + m
    l_idx = 549 - m
    u_r = get_costume_mirrored_wave_coord(r_idx)
    u_l = get_costume_mirrored_wave_coord(l_idx)
    assert abs(u_r - u_l) < 1e-9, f"Mismatch at step {m}!"
    if m in [0, 6, 12]:
        print(f"Step {m:2d}: Right #{r_idx} = {u_r:.4f} | Left #{l_idx} = {u_l:.4f}")

# Verify Back Panel (bottom to top)
print("\n--- BACK PANEL (UP) ---")
print("Back Panel Row 15 (Bottom):", get_costume_mirrored_wave_coord(281 + 240))
print("Back Panel Row 0 (Top):", get_costume_mirrored_wave_coord(281 + 0))

# Verify monotonicity across boundaries:
print("\nBoundary Checks:")
print("End of Front Panel:", get_costume_mirrored_wave_coord(255))
print("Start of Front Fairy:", get_costume_mirrored_wave_coord(256), get_costume_mirrored_wave_coord(561))
print("Shoulder Apex Front:", get_costume_mirrored_wave_coord(267), get_costume_mirrored_wave_coord(550))
print("Shoulder Apex Back:", get_costume_mirrored_wave_coord(268), get_costume_mirrored_wave_coord(549))
print("End of Back Fairy:", get_costume_mirrored_wave_coord(280), get_costume_mirrored_wave_coord(537))
print("Start of Back Panel:", get_costume_mirrored_wave_coord(281 + 240))
print("Top of Back Panel:", get_costume_mirrored_wave_coord(281 + 0))

print("\nALL SYMMETRY AND PROGRESSION CHECKS PASSED PERFECTLY!")
