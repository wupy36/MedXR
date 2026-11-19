/* @ds-bundle: {"format":4,"namespace":"MedXR","components":[{"name":"Button"},{"name":"StepCard"},{"name":"SnapTarget"},{"name":"VitalReadout"},{"name":"Waveform"},{"name":"AlarmBanner"},{"name":"ModuleCard"},{"name":"SegmentedControl"},{"name":"MainMenu"}]} */
(function () {
  var R = window.React, h = R.createElement;
  function cx() { return Array.prototype.filter.call(arguments, Boolean).join(' '); }

  var ICONS = {
    check: [['path', { d: 'M5 12.5l4.5 4.5L19 7.5' }]],
    cross: [['path', { d: 'M6 6l12 12M18 6L6 18' }]],
    alert: [['path', { d: 'M12 3.5L22 20.5H2z' }], ['path', { d: 'M12 10v4.5M12 17.5v.01' }]],
    alertFilled: [['path', { d: 'M12 3.5L22 20.5H2z', fill: 'currentColor' }], ['path', { d: 'M12 10v4.5M12 17.5v.01', style: { stroke: 'var(--signal-red)' } }]],
    info: [['circle', { cx: 12, cy: 12, r: 9 }], ['path', { d: 'M12 11v5.5M12 7.5v.01' }]],
    hand: [['path', { d: 'M8 13V6.5a1.5 1.5 0 013 0V12m0-6.5a1.5 1.5 0 013 0V12m0-4.5a1.5 1.5 0 013 0V15a6 6 0 01-6 6h-.5a6 6 0 01-5-2.7L4 15.5a1.5 1.5 0 012.5-1.7L8 15.5' }]],
    clock: [['circle', { cx: 12, cy: 12, r: 9 }], ['path', { d: 'M12 7v5l3 2' }]],
    lock: [['rect', { x: 5, y: 11, width: 14, height: 10, rx: 2 }], ['path', { d: 'M8 11V8a4 4 0 018 0v3' }]],
    play: [['path', { d: 'M8 5.5v13l10.5-6.5z', fill: 'currentColor' }]],
    gear: [['circle', { cx: 12, cy: 12, r: 3 }], ['path', { d: 'M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1' }]],
    user: [['circle', { cx: 12, cy: 8, r: 4 }], ['path', { d: 'M4 21a8 8 0 0116 0' }]],
    target: [['circle', { cx: 12, cy: 12, r: 8, strokeDasharray: '3 3' }], ['circle', { cx: 12, cy: 12, r: 2 }]]
  };

  function Icon(p) {
    var size = p.size || 24, parts = ICONS[p.name] || [];
    return h('svg', { className: 'mx-icon', width: size, height: size, viewBox: '0 0 24 24', fill: 'none', stroke: 'currentColor', strokeWidth: 2, strokeLinecap: 'round', strokeLinejoin: 'round', 'aria-hidden': true },
      parts.map(function (el, i) { return h(el[0], Object.assign({ key: i }, el[1])); }));
  }

  function Button(p) {
    var variant = p.variant || 'secondary';
    var rest = Object.assign({}, p); delete rest.variant; delete rest.icon; delete rest.hover; delete rest.children;
    return h('button', Object.assign(rest, { className: cx('mx-btn', 'mx-btn-' + variant, p.hover && 'is-hover', p.className) }),
      p.icon ? h(Icon, { name: p.icon }) : null, p.children);
  }

  function StepCard(p) {
    var total = p.total || 1, step = p.step || 1, bars = [];
    for (var i = 1; i <= total; i++) bars.push(h('span', { key: i, className: i <= step ? 'is-done' : '' }));
    return h('section', { className: 'mx-panel' },
      h('div', { className: 'mx-panel-progress', 'aria-hidden': true }, bars),
      h('div', { className: 'mx-panel-step' }, (p.module ? p.module + ' · ' : '') + 'Step ' + step + ' of ' + total),
      h('h2', { className: 'mx-panel-title' }, p.title),
      p.children ? h('p', { className: 'mx-panel-body' }, p.children) : null,
      p.actions ? h('div', { className: 'mx-panel-actions' }, p.actions) : null);
  }

  // Bone silhouette: shaft + four condyle discs. Same shapes reused for ghost, ring and piece.
  function boneShapes(cls) {
    return h('g', { className: cls },
      h('rect', { x: 40, y: 36, width: 140, height: 24, rx: 12 }),
      h('circle', { cx: 34, cy: 30, r: 18 }), h('circle', { cx: 34, cy: 66, r: 18 }),
      h('circle', { cx: 186, cy: 30, r: 18 }), h('circle', { cx: 186, cy: 66, r: 18 }));
  }
  var SNAP_STATUS = {
    ghost: { text: 'Target', icon: 'target' },
    held: { text: 'Holding', icon: 'hand' },
    near: { text: 'Almost there', icon: 'alert' },
    placed: { text: 'Placed', icon: 'check' },
    wrong: { text: 'Wrong spot', icon: 'cross' }
  };

  function SnapTarget(p) {
    var state = p.state || 'ghost', st = SNAP_STATUS[state];
    var ring = state === 'near' || state === 'wrong';
    var badge = state === 'placed' || state === 'wrong';
    return h('figure', { className: cx('mx-snap', 'is-' + state), style: { margin: 0 } },
      h('svg', { width: 176, height: 80, viewBox: '0 -2 220 100', role: 'img', 'aria-label': (p.label || 'Bone') + ': ' + st.text },
        state === 'ghost' ? boneShapes('ghost') : null,
        ring ? boneShapes('ring') : null,
        state !== 'ghost' ? boneShapes('piece') : null,
        badge ? h('g', null,
          h('circle', { className: 'badge', cx: 110, cy: 48, r: 18 }),
          h('path', { className: 'badge-mark', d: state === 'placed' ? 'M102 48.5l5.5 5.5L119 42.5' : 'M103 41l14 14M117 41l-14 14' })) : null),
      h('figcaption', null,
        h('div', { className: 'mx-snap-status' }, h(Icon, { name: st.icon, size: 20 }), st.text),
        h('div', { className: 'mx-snap-hint' }, p.label + (p.hint ? ' · ' + p.hint : ''))));
  }

  function VitalReadout(p) {
    var state = p.state || 'normal';
    var tag = state === 'alarm' ? h(Icon, { name: 'alert', size: 18 })
      : state === 'changed' ? h('span', null, 'SET?')
      : state === 'confirmed' ? h(Icon, { name: 'check', size: 18 }) : null;
    return h('div', { className: cx('mx-vital', 'is-' + state) },
      h('div', { className: 'mx-vital-head' }, h('span', null, p.label), tag),
      h('div', { className: 'mx-vital-value' }, p.value),
      h('div', { className: 'mx-vital-unit' }, p.unit),
      p.setpoint != null ? h('div', { className: 'mx-vital-set' }, 'set ' + p.setpoint) : null);
  }

  // Synthetic volume-control breath: square-ish pressure, decelerating inspiratory flow, passive exhale.
  function sample(channel, phase, ti) {
    if (channel === 'flow') {
      if (phase < ti) return 0.9 - 0.6 * (phase / ti);
      return -0.95 * Math.exp(-(phase - ti) / 0.09);
    }
    if (phase < ti) return 0.2 + 0.75 * (1 - Math.exp(-phase / 0.04));
    return 0.2 + 0.75 * Math.exp(-(phase - ti) / 0.05);
  }

  function Waveform(p) {
    var channel = p.channel || 'pressure', w = p.width || 480, ht = p.height || 120, breaths = p.breaths || 3, ti = p.inspFraction || 0.33;
    var bipolar = channel === 'flow', pts = [], n = 240;
    for (var i = 0; i <= n; i++) {
      var t = i / n * breaths, v = sample(channel, t - Math.floor(t), ti);
      var y = bipolar ? ht / 2 - v * (ht / 2 - 4) : ht - 4 - v * (ht - 8);
      pts.push((i ? 'L' : 'M') + (i / n * w).toFixed(1) + ' ' + y.toFixed(1));
    }
    var base = bipolar ? ht / 2 : ht - 4 - 0.2 * (ht - 8), grid = [];
    for (var g = 1; g < 4; g++) grid.push(h('line', { key: g, className: 'grid', x1: 0, x2: w, y1: ht * g / 4, y2: ht * g / 4 }));
    return h('div', { className: cx('mx-wave', 'mx-wave-' + channel), style: { width: w + 32 } },
      h('div', { className: 'mx-wave-head' }, h('span', null, p.label || (bipolar ? 'Flow' : 'Paw')), h('span', null, p.unit || (bipolar ? 'L/min' : 'cmH2O'))),
      h('svg', { width: w, height: ht, viewBox: '0 0 ' + w + ' ' + ht, 'aria-hidden': true },
        grid, h('line', { className: 'base', x1: 0, x2: w, y1: base, y2: base }), h('path', { className: 'trace', d: pts.join('') })));
  }

  var ALARM_ICON = { high: 'alertFilled', medium: 'alert', low: 'info' };
  function AlarmBanner(p) {
    var pr = p.priority || 'high';
    return h('div', { className: cx('mx-alarm', 'mx-alarm-' + pr), role: pr === 'high' ? 'alert' : 'status' },
      h(Icon, { name: ALARM_ICON[pr], size: 32 }),
      h('div', null, h('p', { className: 'mx-alarm-title' }, p.title), p.children ? h('p', { className: 'mx-alarm-body' }, p.children) : null));
  }

  // ---- Hub ----
  function ModuleArt(p) {
    if (p.art === 'anatomy') return h('svg', { width: 220, height: 100, viewBox: '0 -2 220 100', 'aria-hidden': true }, h('g', { className: 'mx-snap' }, boneShapes('piece')));
    if (p.art === 'ventilator') {
      var pts = [], n = 160;
      for (var i = 0; i <= n; i++) { var t = i / n * 2; pts.push((i ? 'L' : 'M') + (i / n * 240).toFixed(1) + ' ' + (92 - sample('pressure', t - Math.floor(t), 0.33) * 84).toFixed(1)); }
      return h('svg', { width: 240, height: 100, viewBox: '0 0 240 100', 'aria-hidden': true }, h('path', { className: 'mx-module-trace', d: pts.join('') }));
    }
    return h('div', { className: 'mx-module-soon' }, h(Icon, { name: 'lock', size: 32 }));
  }

  function ModuleCard(p) {
    var state = p.state || 'default', locked = state === 'locked', steps = p.steps || 0, done = p.done || 0;
    var bars = [];
    for (var i = 1; i <= steps; i++) bars.push(h('span', { key: i, className: i <= done ? 'is-done' : '' }));
    return h('article', { className: cx('mx-module', 'is-' + state), 'aria-disabled': locked || undefined },
      h('div', { className: 'mx-module-art' }, h(ModuleArt, { art: locked ? 'none' : p.art })),
      h('div', { className: 'mx-module-body' },
        h('h3', { className: 'mx-module-title' }, p.title),
        h('p', { className: 'mx-module-desc' }, p.description),
        h('div', { className: 'mx-module-meta' },
          locked ? h(R.Fragment, null, h(Icon, { name: 'lock', size: 18 }), 'Coming soon')
            : h(R.Fragment, null, h(Icon, { name: 'clock', size: 18 }), p.minutes + ' min', h('span', { className: 'mx-dot' }, '·'), done ? done + ' of ' + steps + ' steps' : 'Not started')),
        !locked && steps ? h('div', { className: 'mx-panel-progress' }, bars) : null,
        state === 'selected' ? h('div', { className: 'mx-module-actions' },
          done ? h(Button, { key: 'r' }, 'Restart') : null,
          h(Button, { key: 's', variant: 'primary', icon: 'play' }, done ? 'Resume' : 'Start')) : null));
  }

  function SegmentedControl(p) {
    return h('div', { className: 'mx-seg', role: 'radiogroup', 'aria-label': p.label },
      (p.options || []).map(function (o) {
        var on = o.value === p.value;
        return h('button', { key: o.value, role: 'radio', 'aria-checked': on, className: cx('mx-seg-opt', on && 'is-on') },
          h('span', { className: 'mx-seg-name' }, o.label), o.hint ? h('span', { className: 'mx-seg-hint' }, o.hint) : null);
      }));
  }

  var DEFAULT_MODULES = [
    { id: 'anatomy', art: 'anatomy', title: 'Anatomy Assembly', description: 'Rebuild the skeleton bone by bone. Each piece snaps into its anatomical position.', minutes: 15, steps: 5, done: 2 },
    { id: 'ventilator', art: 'ventilator', title: 'Ventilator', description: 'Set up a ventilator, read pressure and flow, and respond to alarms.', minutes: 20, steps: 6, done: 0 },
    { id: 'next', title: 'More modules', description: 'New clinical skills are added to the suite as they are built.', state: 'locked' }
  ];
  var MODES = [
    { value: 'learn', label: 'Learn', hint: 'Guided, hints on' },
    { value: 'practice', label: 'Practice', hint: 'Hints on request' },
    { value: 'assess', label: 'Assess', hint: 'Scored, no hints' }
  ];

  function MainMenu(p) {
    var modules = p.modules || DEFAULT_MODULES, sel = p.selected, hov = p.hovered;
    return h('main', { className: 'mx-hub' },
      h('header', { className: 'mx-hub-head' },
        h('div', null, h('h1', { className: 'mx-hub-title' }, 'Med XR Open Suite'), h('p', { className: 'mx-hub-sub' }, 'Choose a module to begin.')),
        h('div', { className: 'mx-hub-tools' },
          h('span', { className: 'mx-hub-user' }, h(Icon, { name: 'user', size: 20 }), p.user || 'Learner'),
          h(Button, { icon: 'gear', 'aria-label': 'Settings' }))),
      h(SegmentedControl, { label: 'Mode', options: MODES, value: p.mode || 'learn' }),
      h('div', { className: 'mx-hub-cards' }, modules.map(function (m) {
        return h(ModuleCard, Object.assign({ key: m.id }, m, { state: m.state || (m.id === sel ? 'selected' : m.id === hov ? 'hover' : 'default') }));
      })),
      h('footer', { className: 'mx-hub-foot' }, h(Icon, { name: 'hand', size: 20 }), 'Point at a module and pull the trigger, or reach out and press it.'));
  }

  var api = { Button: Button, StepCard: StepCard, SnapTarget: SnapTarget, VitalReadout: VitalReadout, Waveform: Waveform, AlarmBanner: AlarmBanner, ModuleCard: ModuleCard, SegmentedControl: SegmentedControl, MainMenu: MainMenu, Icon: Icon };
  window.MedXR = Object.assign(window.MedXR || {}, api);
})();
