with open('simulator/index.html', 'r', encoding='utf-8') as f:
    html = f.read()

import re
matches = re.findall(r'id=["\']([^"\']*(?:tpu|3d|panel|matrix|snap|kam|recess)[^"\']*)["\']', html, re.I)
print("Found IDs in simulator/index.html:")
for m in sorted(set(matches)):
    print(" ", m)
