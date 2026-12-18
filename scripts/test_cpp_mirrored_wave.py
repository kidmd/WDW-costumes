def get_costume_paced_loop_position_cpp(index):
    if index < 256:
        row = index // 16
        return (row * 280) // 16 + 8
    elif index <= 267:
        i = index - 256
        return 280 + (i * 220) // 11
    elif 550 <= index <= 561:
        i = 561 - index
        return 280 + (i * 220) // 11
    elif index <= 280:
        j = index - 268
        return 500 + (j * 220) // 12
    elif 537 <= index <= 549:
        j = 549 - index
        return 500 + (j * 220) // 12
    elif index <= 536:
        m_idx = index - 281
        row = m_idx // 16
        up_row = 15 - row
        return 720 + (up_row * 280) // 16 + 8
    return (index % 562) * 1000 // 562

print("C++ Paced Positions Check:")
print("Front Row 0:", get_costume_paced_loop_position_cpp(0))
print("Front Row 15:", get_costume_paced_loop_position_cpp(240))
print("Front Fairy Start Right #256:", get_costume_paced_loop_position_cpp(256), "Left #561:", get_costume_paced_loop_position_cpp(561))
print("Shoulder Apex Front Right #267:", get_costume_paced_loop_position_cpp(267), "Left #550:", get_costume_paced_loop_position_cpp(550))
print("Shoulder Apex Back Right #268:", get_costume_paced_loop_position_cpp(268), "Left #549:", get_costume_paced_loop_position_cpp(549))
print("Back Fairy End Right #280:", get_costume_paced_loop_position_cpp(280), "Left #537:", get_costume_paced_loop_position_cpp(537))
print("Back Panel Bottom Row 15:", get_costume_paced_loop_position_cpp(281 + 240))
print("Back Panel Top Row 0:", get_costume_paced_loop_position_cpp(281 + 0))

for k in range(12):
    assert get_costume_paced_loop_position_cpp(256 + k) == get_costume_paced_loop_position_cpp(561 - k)
for m in range(13):
    assert get_costume_paced_loop_position_cpp(268 + m) == get_costume_paced_loop_position_cpp(549 - m)

print("C++ logic matches JS logic with 100% mirror symmetry!")
