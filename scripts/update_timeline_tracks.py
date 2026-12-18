import re

with open('simulator/app.js', 'r', encoding='utf-8') as f:
    text = f.read()

# 1. Update renderTimelineLayers layerMap population
old_layer_setup = """    // 2. Identify Distinct Target Layers
    const layerMap = new Map();

    const globalCues = sequenceCues.filter(q => q.targetType === 'global');
    if (globalCues.length > 0 || animationGroups.length === 0) {
        layerMap.set('global', {
            id: 'global',
            name: '🌐 Global Float',
            isGlobal: true,
            cues: globalCues
        });
    }

    // Groups present in cues or active animation groups
    sequenceCues.filter(q => q.targetType === 'group').forEach(q => {
        const key = q.groupId || q.groupName || 'unknown_group';
        if (!layerMap.has(key)) {
            const grp = animationGroups.find(g => g.id === q.groupId);
            layerMap.set(key, {
                id: key,
                name: grp ? `🎡 ${grp.name}` : (q.groupName ? `🎡 ${q.groupName}` : '🎡 Group Layer'),
                isGlobal: false,
                cues: []
            });
        }
        layerMap.get(key).cues.push(q);
    });"""

new_layer_setup = """    // 2. Identify Distinct Target Layers
    const layerMap = new Map();

    if (currentHardwareMode === 'full_costume') {
        const globalCues = sequenceCues.filter(q => q.targetType === 'global');
        layerMap.set('global', {
            id: 'global',
            name: '🌐 360° Overrides (562 LEDs)',
            isGlobal: true,
            cues: globalCues
        });

        const panelCues = sequenceCues.filter(q => q.targetType === 'panels' || q.targetType === 'matrix');
        layerMap.set('panels', {
            id: 'panels',
            name: '🔲 16×16 Panels (512 LEDs)',
            isGlobal: false,
            layerClass: 'panels-layer',
            cues: panelCues
        });

        const fairyCues = sequenceCues.filter(q => q.targetType === 'fairy' || q.targetType === 'fairy_strands');
        layerMap.set('fairy', {
            id: 'fairy',
            name: '✨ Fairy Loops (50 LEDs)',
            isGlobal: false,
            layerClass: 'fairy-layer',
            cues: fairyCues
        });
    } else {
        const globalCues = sequenceCues.filter(q => q.targetType === 'global');
        if (globalCues.length > 0 || animationGroups.length === 0) {
            layerMap.set('global', {
                id: 'global',
                name: '🌐 Global Float',
                isGlobal: true,
                cues: globalCues
            });
        }
    }

    // Groups present in cues or active animation groups
    sequenceCues.filter(q => q.targetType === 'group').forEach(q => {
        const key = q.groupId || q.groupName || 'unknown_group';
        if (!layerMap.has(key)) {
            const grp = animationGroups.find(g => g.id === q.groupId);
            layerMap.set(key, {
                id: key,
                name: grp ? `🎡 ${grp.name}` : (q.groupName ? `🎡 ${q.groupName}` : '🎡 Group Layer'),
                isGlobal: false,
                cues: []
            });
        }
        layerMap.get(key).cues.push(q);
    });"""

# 2. Update cue-target-select in renderCuesList
old_select_markup = """                    <select class="cue-target-select" style="width: 100%; background: #0d1117; color: #fff; border: 1px solid #30363d; border-radius: 4px; padding: 4px; font-size: 11px;">
                        <option value="global" ${cue.targetType === 'global' ? 'selected' : ''}>🌐 Global Float</option>
                        ${animationGroups.map(g => `<option value="group:${g.id}" ${cue.targetType === 'group' && cue.groupId === g.id ? 'selected' : ''}>🎡 Group: ${g.name}</option>`).join('')}
                    </select>"""

new_select_markup = """                    <select class="cue-target-select" style="width: 100%; background: #0d1117; color: #fff; border: 1px solid #30363d; border-radius: 4px; padding: 4px; font-size: 11px;">
                        <option value="global" ${cue.targetType === 'global' ? 'selected' : ''}>🌐 Global 360° Overrides (All 562 LEDs)</option>
                        <option value="panels" ${cue.targetType === 'panels' || cue.targetType === 'matrix' ? 'selected' : ''}>🔲 16×16 Panels (Front & Back)</option>
                        <option value="fairy" ${cue.targetType === 'fairy' || cue.targetType === 'fairy_strands' ? 'selected' : ''}>✨ Fairy Strands (Left & Right)</option>
                        ${animationGroups.map(g => `<option value="group:${g.id}" ${cue.targetType === 'group' && cue.groupId === g.id ? 'selected' : ''}>🎡 Group: ${g.name}</option>`).join('')}
                    </select>"""

# 3. Update cue-target-select change handler
old_change_handler = """            if (val.startsWith('group:')) {
                cue.targetType = 'group';
                cue.groupId = val.replace('group:', '');
                const grp = animationGroups.find(g => g.id === cue.groupId);
                cue.groupName = grp ? grp.name : '';
                if (grp) {
                    // Carry over the animation effect that was selected when the group was created!
                    if (grp.effect) {
                        cue.effect = grp.effect;
                        const effSelect = card.querySelector('.cue-effect-select');
                        if (effSelect) effSelect.value = grp.effect;
                    }
                    if (grp.speedBpm) {
                        cue.speedBpm = grp.speedBpm;
                        const bpmInput = card.querySelector('.cue-bpm-input');
                        if (bpmInput) bpmInput.value = grp.speedBpm;
                    }
                    if (grp.direction !== undefined) {
                        cue.direction = grp.direction;
                        const dirSelect = card.querySelector('.cue-direction-select');
                        if (dirSelect) dirSelect.value = grp.direction;
                    }
                    // If cue has default name, update to reflect group name
                    if (cue.name.startsWith('Cue #') || cue.name.endsWith(' Routine')) {
                        cue.name = `${grp.name} Routine`;
                        const nameInput = card.querySelector('.cue-name-input');
                        if (nameInput) nameInput.value = cue.name;
                    }
                }
            } else {
                cue.targetType = 'global';
                cue.groupId = '';
                cue.groupName = '';
            }
            renderTimelineCueStrip();"""

new_change_handler = """            if (val.startsWith('group:')) {
                cue.targetType = 'group';
                cue.groupId = val.replace('group:', '');
                const grp = animationGroups.find(g => g.id === cue.groupId);
                cue.groupName = grp ? grp.name : '';
                if (grp) {
                    // Carry over the animation effect that was selected when the group was created!
                    if (grp.effect) {
                        cue.effect = grp.effect;
                        const effSelect = card.querySelector('.cue-effect-select');
                        if (effSelect) effSelect.value = grp.effect;
                    }
                    if (grp.speedBpm) {
                        cue.speedBpm = grp.speedBpm;
                        const bpmInput = card.querySelector('.cue-bpm-input');
                        if (bpmInput) bpmInput.value = grp.speedBpm;
                    }
                    if (grp.direction !== undefined) {
                        cue.direction = grp.direction;
                        const dirSelect = card.querySelector('.cue-direction-select');
                        if (dirSelect) dirSelect.value = grp.direction;
                    }
                    // If cue has default name, update to reflect group name
                    if (cue.name.startsWith('Cue #') || cue.name.endsWith(' Routine')) {
                        cue.name = `${grp.name} Routine`;
                        const nameInput = card.querySelector('.cue-name-input');
                        if (nameInput) nameInput.value = cue.name;
                    }
                }
            } else if (val === 'panels') {
                cue.targetType = 'panels';
                cue.groupId = '';
                cue.groupName = '';
                if (cue.name.startsWith('Cue #') || cue.name.endsWith(' Routine')) {
                    cue.name = 'Panels Routine';
                    const nameInput = card.querySelector('.cue-name-input');
                    if (nameInput) nameInput.value = cue.name;
                }
            } else if (val === 'fairy') {
                cue.targetType = 'fairy';
                cue.groupId = '';
                cue.groupName = '';
                if (cue.name.startsWith('Cue #') || cue.name.endsWith(' Routine')) {
                    cue.name = 'Fairy Strands Routine';
                    const nameInput = card.querySelector('.cue-name-input');
                    if (nameInput) nameInput.value = cue.name;
                }
            } else {
                cue.targetType = 'global';
                cue.groupId = '';
                cue.groupName = '';
                if (cue.name.startsWith('Cue #') || cue.name.endsWith(' Routine')) {
                    cue.name = '360° Global Sweep';
                    const nameInput = card.querySelector('.cue-name-input');
                    if (nameInput) nameInput.value = cue.name;
                }
            }
            renderTimelineCueStrip();
            if (typeof renderTimelineLayers === 'function') renderTimelineLayers();"""

# 4. Update layer colorClass check
old_color_class = """            const colorClass = layer.isGlobal 
                ? 'global-layer' 
                : (layerIndex % 3 === 0 ? 'group-layer' : (layerIndex % 3 === 1 ? 'group-layer-alt' : 'group-layer-green'));"""

new_color_class = """            const colorClass = layer.isGlobal 
                ? 'global-layer' 
                : (layer.layerClass 
                    ? layer.layerClass 
                    : (layerIndex % 3 === 0 ? 'group-layer' : (layerIndex % 3 === 1 ? 'group-layer-alt' : 'group-layer-green')));"""

count = 0
if old_layer_setup in text:
    text = text.replace(old_layer_setup, new_layer_setup, 1)
    count += 1
else:
    print('Warning: old_layer_setup not matched')

if old_select_markup in text:
    text = text.replace(old_select_markup, new_select_markup, 1)
    count += 1
else:
    print('Warning: old_select_markup not matched')

if old_change_handler in text:
    text = text.replace(old_change_handler, new_change_handler, 1)
    count += 1
else:
    print('Warning: old_change_handler not matched')

if old_color_class in text:
    text = text.replace(old_color_class, new_color_class, 1)
    count += 1
else:
    print('Warning: old_color_class not matched')

with open('simulator/app.js', 'w', encoding='utf-8') as f:
    f.write(text)

print(f'Successfully applied {count}/4 timeline track updates!')
