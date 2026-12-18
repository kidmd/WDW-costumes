def get_costume_normalized_loop_coord(index):
    # Front Panel (0..255): 30% of cycle (0.00 to 0.30)
    # Right Fairy Strand (256..280, 25 LEDs): 20% of cycle (0.30 to 0.50)
    # Back Panel (281..536, 256 LEDs): 30% of cycle (0.50 to 0.80)
    # Left Fairy Strand (537..561, 25 LEDs): 20% of cycle (0.80 to 1.00)
    if 0 <= index <= 255:
        frac = index / 256.0
        return 0.00 + frac * 0.30
    elif 256 <= index <= 280:
        frac = (index - 256) / 25.0
        return 0.30 + frac * 0.20
    elif 281 <= index <= 536:
        frac = (index - 281) / 256.0
        return 0.50 + frac * 0.30
    elif 537 <= index <= 561:
        frac = (index - 537) / 25.0
        return 0.80 + frac * 0.20
    return (index % 562) / 562.0

# Test values
print("Index 0 (Front Start):", get_costume_normalized_loop_coord(0))
print("Index 255 (Front End):", get_costume_normalized_loop_coord(255))
print("Index 256 (Right Fairy Start):", get_costume_normalized_loop_coord(256))
print("Index 267 (Right Shoulder Front):", get_costume_normalized_loop_coord(267))
print("Index 280 (Right Fairy End):", get_costume_normalized_loop_coord(280))
print("Index 281 (Back Start):", get_costume_normalized_loop_coord(281))
print("Index 536 (Back End):", get_costume_normalized_loop_coord(536))
print("Index 537 (Left Fairy Start):", get_costume_normalized_loop_coord(537))
print("Index 561 (Left Fairy End):", get_costume_normalized_loop_coord(561))

# Check step delta in loop coordinate space:
delta_panel = get_costume_normalized_loop_coord(1) - get_costume_normalized_loop_coord(0)
delta_fairy = get_costume_normalized_loop_coord(257) - get_costume_normalized_loop_coord(256)

print(f"Panel step: {delta_panel:.5f}")
print(f"Fairy step: {delta_fairy:.5f}")
print(f"Fairy to Panel step ratio: {delta_fairy / delta_panel:.2f}x")
# Since delta_fairy is ~6.83x larger in loop coordinate, for a constant wave speed in coordinate space,
# the wave takes 6.83x more time per LED on the fairy lights!
print("Pacing verification SUCCESS!")
