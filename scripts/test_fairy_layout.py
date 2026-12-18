import math

# Normalized shirt space: (x: 0..1, y: 0..1)
# Centerline: x = 0.50
# 16x16 Panel: centered at (0.50, 0.3615), bottom at y = 0.5155, top at y = 0.2075
# Left side of panel: x = 0.3075, Right side: x = 0.6925

def get_bezier_point(p0, p1, p2, p3, t):
    omt = 1.0 - t
    x = omt**3 * p0[0] + 3 * omt**2 * t * p1[0] + 3 * omt * t**2 * p2[0] + t**3 * p3[0]
    y = omt**3 * p0[1] + 3 * omt**2 * t * p1[1] + 3 * omt * t**2 * p2[1] + t**3 * p3[1]
    return (round(x, 4), round(y, 4))

def compute_full_costume_nodes():
    nodes = {}
    
    # -------------------------------------------------------------------------
    # 1. FRONT RIGHT FAIRY STRAND (Wearer's Right / Viewer's Left)
    #    Indices: 256 to 267 (12 LEDs total)
    # -------------------------------------------------------------------------
    # 11 Zig-zagging LEDs along lower rib curve (LEDs 256..266)
    # Guide curve: sweeps from bottom panel (0.50, 0.535) around to lower ribs (0.24, 0.53) up to (0.22, 0.30)
    # 3-wire accordion lanes:
    # Lane 0 (outer): x_offset = -0.018
    # Lane 1 (mid):   x_offset = 0.000
    # Lane 2 (inner): x_offset = +0.018
    
    # Lower sweeping curve points (t=0 at bottom under panel, t=1 near mid-ribs):
    p0 = (0.50, 0.535)
    p1 = (0.36, 0.575)
    p2 = (0.23, 0.570)
    p3 = (0.21, 0.490)
    
    p_up0 = (0.21, 0.490)
    p_up1 = (0.20, 0.420)
    p_up2 = (0.20, 0.350)
    p_up3 = (0.21, 0.280)
    
    front_right_leds = []
    # 11 zig-zag LEDs:
    for i in range(11):
        t = i / 10.0
        # Blend along the rib path:
        if t <= 0.4:
            base_pt = get_bezier_point(p0, p1, p2, p3, t / 0.4)
        else:
            base_pt = get_bezier_point(p_up0, p_up1, p_up2, p_up3, (t - 0.4) / 0.6)
        
        # 3-wire zig-zag offset (0 -> outer, 1 -> mid, 2 -> inner, 3 -> mid, 4 -> outer...)
        lane_cycle = [ -0.018, 0.0, 0.018, 0.0 ]
        offset = lane_cycle[i % 4]
        front_right_leds.append({
            'index': 256 + i,
            'x': round(base_pt[0] + offset, 4),
            'y': base_pt[1],
            'view': 'front',
            'side': 'right',
            'type': 'zigzag'
        })
    
    # LED 267: Single LED on front shoulder, with 10cm gap from LED 266:
    front_right_leds.append({
        'index': 267,
        'x': 0.195,
        'y': 0.175,
        'view': 'front',
        'side': 'right',
        'type': 'shoulder_front'
    })
    
    # -------------------------------------------------------------------------
    # 2. BACK RIGHT FAIRY STRAND (Wearer's Right / Viewer's Right on back view)
    #    Indices: 268 to 280 (13 LEDs total)
    # -------------------------------------------------------------------------
    back_right_leds = []
    # LED 268: Single LED ~5cm down from shoulder crest
    back_right_leds.append({
        'index': 268,
        'x': 0.805, # Mirrored X on back view: 1.0 - 0.195 = 0.805
        'y': 0.175,
        'view': 'back',
        'side': 'right',
        'type': 'shoulder_back'
    })
    
    # 12 Zig-zagging LEDs down back right ribs (LEDs 269..280)
    for i in range(12):
        t = 1.0 - (i / 11.0) # Moving downward toward panel
        if t >= 0.6:
            base_pt = get_bezier_point(p_up0, p_up1, p_up2, p_up3, (t - 0.6) / 0.4)
        else:
            base_pt = get_bezier_point(p0, p1, p2, p3, t / 0.6)
        
        # Mirrored X for back view:
        mirror_x = 1.0 - base_pt[0]
        lane_cycle = [ 0.018, 0.0, -0.018, 0.0 ]
        offset = lane_cycle[i % 4]
        back_right_leds.append({
            'index': 269 + i,
            'x': round(mirror_x + offset, 4),
            'y': base_pt[1],
            'view': 'back',
            'side': 'right',
            'type': 'zigzag'
        })
        
    print(f"Front Right LEDs: {len(front_right_leds)} (indices {front_right_leds[0]['index']}..{front_right_leds[-1]['index']})")
    print(f"Back Right LEDs: {len(back_right_leds)} (indices {back_right_leds[0]['index']}..{back_right_leds[-1]['index']})")

if __name__ == '__main__':
    compute_full_costume_nodes()
