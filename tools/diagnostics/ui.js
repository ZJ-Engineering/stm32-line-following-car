/*
 * STM32 离线诊断界面控制器（无依赖，配合 analysis.js 使用）。
 * 约束：仅使用 DOM API + textContent，不使用 innerHTML 或任何外部资源。
 */
(function () {
  'use strict';

  var SVG_NS = 'http://www.w3.org/2000/svg';
  var MAX_TABLE_ROWS = 500;
  var KNOWN_DEMO_FILES = ['course-demo.csv', 'diag-replay-sample.csv'];

  var SOURCE_LABELS = {
    'unspecified': '未指定（待用户确认）',
    'demo-sim': '用户标记：软件演示 / 模拟样例',
    'pc-replay': '用户标记：PC 回放输出（非物理仿真）',
    'hw-unverified': '用户标记：实车采集（待人工核实）'
  };

  var SCHEMA_LABELS = {
    'replay-input-basic': '回放输入 (基础: time_ms, pattern)',
    'replay-input-extended': '回放输入 (扩展: 含遥测字段)',
    'replay-output-basic': '回放输出 (基础: 含控制/PID)',
    'replay-output-extended': '回放输出 (扩展: 含遥测/控制/PID)',
    'trace': 'Trace 快照格式 (不证明实车采集)'
  };

  var COMPARE_METRICS = [
    { key: 'sampleCount', label: '样本数 (count)', digits: 0 },
    { key: 'durationMs', label: '总时长 (ms)', digits: 0 },
    { key: 'meanAbsoluteError', label: 'MAE 平均绝对误差', digits: 2 },
    { key: 'rmsError', label: 'RMS 均方根误差', digits: 2 },
    { key: 'outputVariation', label: '转向指令平均变化 (PWM差/步)', digits: 2 },
    { key: 'leftAtLimitCount', label: '左 |PWM|=100 次数', digits: 0 },
    { key: 'rightAtLimitCount', label: '右 |PWM|=100 次数', digits: 0 },
    { key: 'lineLostCount', label: '图样 0x00 丢线候选次数', digits: 0 },
    { key: 'stopCount', label: '进入停车次数', digits: 0 }
  ];

  var state = {
    primary: null,
    compare: null,
    primaryLoad: 0,
    compareLoad: 0
  };

  var el = {};

  function byId(id) {
    return document.getElementById(id);
  }

  function clearNode(node) {
    while (node.firstChild) node.removeChild(node.firstChild);
  }

  function createEl(tag, className, text) {
    var node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function createSvg(tag, attrs, text) {
    var node = document.createElementNS(SVG_NS, tag);
    if (attrs) {
      var keys = Object.keys(attrs);
      for (var i = 0; i < keys.length; i++) {
        node.setAttribute(keys[i], String(attrs[keys[i]]));
      }
    }
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function setVisible(node, show) {
    if (show) node.classList.remove('hidden');
    else node.classList.add('hidden');
  }

  function formatNumber(val, digits) {
    if (val === null || val === undefined || !isFinite(val)) return '不可得';
    if (digits === 0) return String(Math.round(val));
    return Number(val).toFixed(digits);
  }

  function formatHex(val) {
    if (val === null || val === undefined) return '不可得';
    var s = val.toString(16).toUpperCase();
    return '0x' + (s.length < 2 ? '0' + s : s);
  }

  function isKnownDemoName(filename) {
    var lower = String(filename || '').toLowerCase();
    for (var i = 0; i < KNOWN_DEMO_FILES.length; i++) {
      if (lower === KNOWN_DEMO_FILES[i]) return true;
    }
    return false;
  }

  function hasSimulatedComment(text) {
    var head = String(text || '').slice(0, 500);
    return head.indexOf('SIMULATED SAMPLE DATA') !== -1 || head.indexOf('软件模拟回放样例') !== -1;
  }

  function computePeriodStats(rows) {
    if (!rows || rows.length < 2) {
      return { min: null, median: null, max: null, count: 0 };
    }
    var deltas = [];
    for (var i = 1; i < rows.length; i++) {
      var d = rows[i].timeMs - rows[i - 1].timeMs;
      if (isFinite(d) && d > 0) deltas.push(d);
    }
    if (!deltas.length) return { min: null, median: null, max: null, count: 0 };
    deltas.sort(function (a, b) { return a - b; });
    var mid = Math.floor(deltas.length / 2);
    var med = deltas.length % 2 === 1 ? deltas[mid] : (deltas[mid - 1] + deltas[mid]) / 2;
    return { min: deltas[0], median: med, max: deltas[deltas.length - 1], count: deltas.length };
  }

  function hasAnyValue(rows, key) {
    for (var i = 0; i < rows.length; i++) {
      if (rows[i][key] !== null && rows[i][key] !== undefined) return true;
    }
    return false;
  }

  function showError(targetEl, title, err) {
    var msg = title + '：';
    if (err && err.name === 'DiagnosticsError') {
      msg += '[' + (err.code || 'ERROR') + '] ';
      if (err.line) msg += '第 ' + err.line + ' 行 - ';
      msg += err.message;
    } else if (err && err.message) {
      msg += err.message;
    } else {
      msg += String(err);
    }
    targetEl.textContent = msg;
    setVisible(targetEl, true);
  }

  function hideError(targetEl) {
    targetEl.textContent = '';
    setVisible(targetEl, false);
  }

  function buildAxisSvg(config) {
    var W = 880;
    var H = config.height || 230;
    var pad = { top: 24, right: 20, bottom: 40, left: 62 };
    var plotW = W - pad.left - pad.right;
    var plotH = H - pad.top - pad.bottom;

    var rows = config.rows;
    var tMin = rows[0].timeMs;
    var tMax = rows[rows.length - 1].timeMs;
    if (tMax <= tMin) tMax = tMin + 1;

    var yMin = config.yMin;
    var yMax = config.yMax;
    if (yMax <= yMin) {
      yMin -= 1;
      yMax += 1;
    }

    function sx(t) {
      return pad.left + ((t - tMin) / (tMax - tMin)) * plotW;
    }
    function sy(v) {
      return pad.top + plotH - ((v - yMin) / (yMax - yMin)) * plotH;
    }

    var svg = createSvg('svg', {
      viewBox: '0 0 ' + W + ' ' + H,
      class: 'chart-svg',
      role: 'img',
      'aria-label': config.title
    });
    svg.appendChild(createSvg('title', null, config.title));
    svg.appendChild(createSvg('desc', null, config.desc || config.title));

    // 绘图区背景与边框
    svg.appendChild(createSvg('rect', {
      x: pad.left, y: pad.top, width: plotW, height: plotH,
      fill: '#fcfdfe', stroke: '#cbd5e1', 'stroke-width': 1
    }));

    // 事件标记底层：停车红底区间 + 丢线虚线
    for (var ri = 0; ri < rows.length; ri++) {
      var r = rows[ri];
      var x = sx(r.timeMs);
      if (r.stop === true) {
        var nextX = ri + 1 < rows.length ? sx(rows[ri + 1].timeMs) : pad.left + plotW;
        var sw = Math.max(3, nextX - x);
        svg.appendChild(createSvg('rect', {
          x: x, y: pad.top, width: sw, height: plotH,
          fill: 'rgba(220, 38, 38, 0.14)'
        }));
      }
      if (r.lineLost === true) {
        svg.appendChild(createSvg('line', {
          x1: x, y1: pad.top, x2: x, y2: pad.top + plotH,
          stroke: '#d97706', 'stroke-width': 1, 'stroke-dasharray': '3,3', opacity: 0.7
        }));
      }
    }

    // Y 轴网格与刻度
    var yTicks = config.yTicks || 5;
    for (var yi = 0; yi < yTicks; yi++) {
      var ratio = yTicks === 1 ? 0.5 : yi / (yTicks - 1);
      var yVal = yMin + ratio * (yMax - yMin);
      var yy = sy(yVal);
      svg.appendChild(createSvg('line', {
        x1: pad.left, y1: yy, x2: pad.left + plotW, y2: yy,
        stroke: '#e5e7eb', 'stroke-width': 1
      }));
      var yText = config.formatY ? config.formatY(yVal) : formatNumber(yVal, config.yDigits || 0);
      svg.appendChild(createSvg('text', {
        x: pad.left - 7, y: yy + 4,
        'text-anchor': 'end', 'font-size': 11, fill: '#475569',
        'font-family': 'ui-monospace, Consolas, monospace'
      }, yText));
    }

    // 参考水平线（0 线、±100 上限）
    if (config.refLines) {
      for (var li = 0; li < config.refLines.length; li++) {
        var ref = config.refLines[li];
        if (ref.value < yMin || ref.value > yMax) continue;
        var ry = sy(ref.value);
        svg.appendChild(createSvg('line', {
          x1: pad.left, y1: ry, x2: pad.left + plotW, y2: ry,
          stroke: ref.color || '#64748b',
          'stroke-width': ref.width || 1,
          'stroke-dasharray': ref.dash || '4,4'
        }));
        if (ref.label) {
          svg.appendChild(createSvg('text', {
            x: pad.left + plotW - 4, y: ry - 3,
            'text-anchor': 'end', 'font-size': 10, fill: ref.color || '#475569',
            'font-family': 'ui-monospace, Consolas, monospace'
          }, ref.label));
        }
      }
    }

    // X 轴刻度
    var xTicks = 6;
    for (var xi = 0; xi < xTicks; xi++) {
      var xr = xi / (xTicks - 1);
      var tVal = tMin + xr * (tMax - tMin);
      var xx = sx(tVal);
      svg.appendChild(createSvg('line', {
        x1: xx, y1: pad.top + plotH, x2: xx, y2: pad.top + plotH + 4,
        stroke: '#64748b', 'stroke-width': 1
      }));
      svg.appendChild(createSvg('text', {
        x: xx, y: pad.top + plotH + 17,
        'text-anchor': xi === 0 ? 'start' : (xi === xTicks - 1 ? 'end' : 'middle'),
        'font-size': 11, fill: '#475569',
        'font-family': 'ui-monospace, Consolas, monospace'
      }, Math.round(tVal)));
    }

    // 曲线系列
    for (var si = 0; si < config.series.length; si++) {
      var s = config.series[si];
      var dParts = [];
      var penDown = false;
      for (var pi = 0; pi < rows.length; pi++) {
        var pv = rows[pi][s.key];
        if (pv === null || pv === undefined || !isFinite(pv)) {
          penDown = false;
          continue;
        }
        var px = sx(rows[pi].timeMs).toFixed(1);
        var py = sy(pv).toFixed(1);
        dParts.push((penDown ? 'L' : 'M') + px + ' ' + py);
        penDown = true;
      }
      if (dParts.length > 0) {
        svg.appendChild(createSvg('path', {
          d: dParts.join(' '),
          fill: 'none',
          stroke: s.color,
          'stroke-width': s.width || 1.8,
          'stroke-linejoin': 'round',
          'stroke-linecap': 'round'
        }));
      }
      // 稀疏采样点增强可读性
      if (rows.length <= 80) {
        for (var di = 0; di < rows.length; di++) {
          var dv = rows[di][s.key];
          if (dv === null || dv === undefined || !isFinite(dv)) continue;
          svg.appendChild(createSvg('circle', {
            cx: sx(rows[di].timeMs).toFixed(1),
            cy: sy(dv).toFixed(1),
            r: 2.3,
            fill: s.color
          }));
        }
      }
    }

    // 顶部事件标记：丢线橙三角 / 停车红叉 / |PWM|=100 紫菱形
    for (var mi = 0; mi < rows.length; mi++) {
      var mr = rows[mi];
      var mx = sx(mr.timeMs);
      if (mr.lineLost === true) {
        svg.appendChild(createSvg('polygon', {
          points: (mx - 3.5) + ',' + (pad.top - 10) + ' ' + (mx + 3.5) + ',' + (pad.top - 10) + ' ' + mx + ',' + (pad.top - 3),
          fill: '#d97706'
        }));
      }
      if (mr.stop === true) {
        svg.appendChild(createSvg('line', {
          x1: mx - 3, y1: pad.top - 15, x2: mx + 3, y2: pad.top - 9,
          stroke: '#dc2626', 'stroke-width': 1.6
        }));
        svg.appendChild(createSvg('line', {
          x1: mx + 3, y1: pad.top - 15, x2: mx - 3, y2: pad.top - 9,
          stroke: '#dc2626', 'stroke-width': 1.6
        }));
      }
      if (mr.leftAtLimit === true || mr.rightAtLimit === true) {
        var dy = pad.top + 5;
        svg.appendChild(createSvg('polygon', {
          points: mx + ',' + (dy - 4) + ' ' + (mx + 4) + ',' + dy + ' ' + mx + ',' + (dy + 4) + ' ' + (mx - 4) + ',' + dy,
          fill: '#6b21a8'
        }));
      }
    }

    // 轴单位标签
    svg.appendChild(createSvg('text', {
      x: pad.left + plotW / 2, y: H - 6,
      'text-anchor': 'middle', 'font-size': 11.5, fill: '#334155', 'font-weight': 600
    }, '相对时间 timeMs (ms)'));

    svg.appendChild(createSvg('text', {
      x: 15, y: pad.top + plotH / 2,
      'text-anchor': 'middle', 'font-size': 11.5, fill: '#334155', 'font-weight': 600,
      transform: 'rotate(-90 15 ' + (pad.top + plotH / 2) + ')'
    }, config.yUnitLabel));

    return svg;
  }

  function renderProvenanceBadges() {
    clearNode(el.primaryBadges);
    clearNode(el.primaryGuidance);
    clearNode(el.primaryWarnings);
    setVisible(el.primaryBadges, false);
    setVisible(el.primaryGuidance, false);
    setVisible(el.primaryWarnings, false);

    var p = state.primary;
    if (!p) return;

    var ds = p.dataset;
    var userClass = el.primarySourceClass.value;

    el.primaryBadges.appendChild(createEl('span', 'badge badge-accent', '文件: ' + p.name));
    el.primaryBadges.appendChild(createEl('span', 'badge badge-accent', 'Schema: ' + ds.schema));
    el.primaryBadges.appendChild(createEl('span', 'badge', SCHEMA_LABELS[ds.schema] || ds.kind));
    el.primaryBadges.appendChild(createEl('span', 'badge', SOURCE_LABELS[userClass] || userClass));

    if (p.isKnownDemo || p.hasSimComment) {
      el.primaryBadges.appendChild(createEl('span', 'badge badge-warn', '已知软件演示/模拟样例（非实车）'));
    }
    if (ds.kind === 'trace') {
      el.primaryBadges.appendChild(createEl('span', 'badge badge-warn', '注意：Trace 结构本身不证明实车采集'));
    }
    if (ds.kind === 'replay-output') {
      el.primaryBadges.appendChild(createEl('span', 'badge badge-warn', '软件序列回放输出，非车辆物理仿真'));
    }
    if (ds.kind === 'replay-input') {
      el.primaryBadges.appendChild(createEl('span', 'badge badge-limit', '原始回放 INPUT：控制字段不可得'));
    }
    setVisible(el.primaryBadges, true);

    // 针对 replay-input / trace 的指引说明
    if (ds.kind === 'replay-input') {
      el.primaryGuidance.appendChild(createEl('div', null,
        '当前文件是原始回放输入（' + ds.schema + '）。error、left_pwm、right_pwm、p/i/d、phase、confidence、stop 均不可得（不填 0）。'));
      var cmdLine = createEl('div', null, '请在仓库根目录运行现有 PC 回放命令生成完整诊断输出：');
      cmdLine.style.marginTop = '4px';
      cmdLine.appendChild(createEl('code', 'code-inline', '.\\tests\\run.ps1 -ReplayInput <输入文件路径>'));
      cmdLine.appendChild(document.createTextNode('（全黑终点停车模式附加 '));
      cmdLine.appendChild(createEl('code', 'code-inline', '-AllBlackStop'));
      cmdLine.appendChild(document.createTextNode('），然后加载生成的 '));
      cmdLine.appendChild(createEl('code', 'code-inline', 'Build/replay-output.csv'));
      cmdLine.appendChild(document.createTextNode('。'));
      el.primaryGuidance.appendChild(cmdLine);
      setVisible(el.primaryGuidance, true);
    } else if (ds.kind === 'trace') {
      el.primaryGuidance.appendChild(createEl('div', null,
        'Trace 表头与格式仅说明记录结构，不证明数据来自真实硬件采集。请结合实验记录确认来源；Trace 中不包含 P/I/D 分量，界面显示为不可得。'));
      setVisible(el.primaryGuidance, true);
    }

    if (ds.warnings && ds.warnings.length > 0) {
      for (var i = 0; i < ds.warnings.length; i++) {
        el.primaryWarnings.appendChild(createEl('li', null, ds.warnings[i]));
      }
      setVisible(el.primaryWarnings, true);
    }
  }

  function addMetricCard(grid, label, valueText, isNa, note) {
    var card = createEl('div', 'metric-card');
    card.appendChild(createEl('div', 'metric-label', label));
    card.appendChild(createEl('div', isNa ? 'metric-value is-na' : 'metric-value', valueText));
    if (note) card.appendChild(createEl('div', 'metric-note', note));
    grid.appendChild(card);
  }

  function renderSummary() {
    clearNode(el.metricsGrid);
    var p = state.primary;
    if (!p) {
      setVisible(el.summarySection, false);
      return;
    }
    var s = p.summary;
    var pr = p.period;
    el.summarySchemaNote.textContent = p.dataset.kind + ' · ' + p.dataset.schema;

    addMetricCard(el.metricsGrid, '样本数', String(s.sampleCount), false, '有效数据行');
    addMetricCard(el.metricsGrid, '总时长 (ms)', String(s.durationMs), false, '相对首行');
    addMetricCard(
      el.metricsGrid,
      '采样周期 (ms)',
      pr.count > 0 ? (pr.min + ' / ' + formatNumber(pr.median, 1) + ' / ' + pr.max) : '不可得',
      pr.count === 0,
      '最小 / 中位 / 最大'
    );
    addMetricCard(el.metricsGrid, 'MAE 平均绝对误差', formatNumber(s.meanAbsoluteError, 2), s.meanAbsoluteError === null, 'error 单位');
    addMetricCard(el.metricsGrid, 'RMS 均方根误差', formatNumber(s.rmsError, 2), s.rmsError === null, 'error 单位');
    addMetricCard(el.metricsGrid, '转向指令平均变化', formatNumber(s.outputVariation, 2), s.outputVariation === null, '|Δ(L-R)|/步');
    addMetricCard(el.metricsGrid, '左 |PWM|=100 次数', s.leftAtLimitCount === null ? '不可得' : String(s.leftAtLimitCount), s.leftAtLimitCount === null, '仅命令上限');
    addMetricCard(el.metricsGrid, '右 |PWM|=100 次数', s.rightAtLimitCount === null ? '不可得' : String(s.rightAtLimitCount), s.rightAtLimitCount === null, '仅命令上限');
    addMetricCard(el.metricsGrid, '丢线候选次数 (0x00)', s.lineLostCount === null ? '不可得' : String(s.lineLostCount), s.lineLostCount === null, '按传感器图样');
    addMetricCard(el.metricsGrid, '进入停车次数', s.stopCount === null ? '不可得' : String(s.stopCount), s.stopCount === null, 'stopReason != 0');

    setVisible(el.summarySection, true);
  }

  function renderErrorChart() {
    clearNode(el.errorChartContainer);
    el.errorChartCaption.textContent = '';
    var p = state.primary;
    if (!p) {
      setVisible(el.timelineSection, false);
      return;
    }
    var rows = p.dataset.rows;
    var hasErr = hasAnyValue(rows, 'error');
    var patKey = p.dataset.kind === 'replay-input' ? 'rawPattern' : 'filteredPattern';
    var hasPat = hasAnyValue(rows, patKey);

    if (hasErr) {
      var minE = 0, maxE = 0;
      for (var i = 0; i < rows.length; i++) {
        var e = rows[i].error;
        if (e === null) continue;
        if (e < minE) minE = e;
        if (e > maxE) maxE = e;
      }
      var padE = Math.max(10, Math.round((maxE - minE) * 0.15));
      var svg = buildAxisSvg({
        rows: rows,
        title: '误差 error 随相对时间变化图',
        desc: '含丢线候选、停车与 PWM 到达命令上限标记',
        yMin: minE - padE,
        yMax: maxE + padE,
        yDigits: 0,
        yUnitLabel: 'error (位置偏差)',
        refLines: [{ value: 0, color: '#64748b', dash: '4,4', label: '0' }],
        series: [{ key: 'error', color: '#0f5cc0', width: 2 }]
      });
      el.errorChartContainer.appendChild(svg);
      el.errorChartCaption.textContent = '纵轴为控制器输入位置偏差 error（无量纲），横轴为相对时间 timeMs（ms）。';
    } else if (hasPat) {
      var svgPat = buildAxisSvg({
        rows: rows,
        title: '原始传感器图样 rawPattern 随相对时间变化图',
        desc: '当前为回放 INPUT，无 error 字段；展示 7 路灰度位图数值 0x00..0x7F',
        yMin: 0,
        yMax: 127,
        yTicks: 5,
        formatY: function (v) { return formatHex(Math.round(v)); },
        yUnitLabel: 'rawPattern (0x00..0x7F)',
        refLines: [{ value: 0, color: '#d97706', dash: '4,4', label: '0x00 无黑线' }],
        series: [{ key: patKey, color: '#475569', width: 1.8 }]
      });
      el.errorChartContainer.appendChild(svgPat);
      el.errorChartCaption.textContent = '当前文件不含 error 字段（显示为不可得）。上图仅展示 7 路灰度原始位图 ' + patKey + '（0x00 为丢线候选）。';
    } else {
      el.errorChartContainer.appendChild(createEl('div', 'chart-empty', 'error 与传感器图样字段均不可得，无法绘制时间线。'));
    }

    setVisible(el.timelineSection, true);
  }

  function renderPwmChart() {
    clearNode(el.pwmChartContainer);
    el.pwmChartCaption.textContent = '';
    var p = state.primary;
    if (!p) {
      setVisible(el.pwmSection, false);
      return;
    }
    var rows = p.dataset.rows;
    var hasL = hasAnyValue(rows, 'leftPwm');
    var hasR = hasAnyValue(rows, 'rightPwm');
    if (!hasL && !hasR) {
      el.pwmChartContainer.appendChild(createEl('div', 'chart-empty',
        'left_pwm / right_pwm 字段不可得（例如原始 replay-input）。请运行 PC 回放命令生成输出 CSV 后查看。'));
      setVisible(el.pwmSection, true);
      return;
    }
    var series = [];
    if (hasL) series.push({ key: 'leftPwm', color: '#0369a1', width: 1.9 });
    if (hasR) series.push({ key: 'rightPwm', color: '#c2410c', width: 1.9 });

    var svg = buildAxisSvg({
      rows: rows,
      title: '左右有符号 PWM 指令曲线',
      desc: '范围 -100 到 +100，含 ±100 命令上限参考线及事件标记',
      yMin: -108,
      yMax: 108,
      yTicks: 5,
      yDigits: 0,
      yUnitLabel: '有符号 PWM (-100..+100)',
      refLines: [
        { value: 100, color: '#6b21a8', dash: '5,3', label: '+100 上限' },
        { value: 0, color: '#64748b', dash: '3,3', label: '0' },
        { value: -100, color: '#6b21a8', dash: '5,3', label: '-100 上限' }
      ],
      series: series
    });
    el.pwmChartContainer.appendChild(svg);
    el.pwmChartCaption.textContent = '紫菱形与 ±100 虚线仅表示命令值 |PWM|=100，不代表实测电机饱和或电压不足。';
    setVisible(el.pwmSection, true);
  }

  function renderPidChart() {
    clearNode(el.pidChartContainer);
    var p = state.primary;
    if (!p) {
      setVisible(el.pidSection, false);
      return;
    }
    var rows = p.dataset.rows;
    var hasP = hasAnyValue(rows, 'p');
    var hasI = hasAnyValue(rows, 'i');
    var hasD = hasAnyValue(rows, 'd');
    if (!hasP && !hasI && !hasD) {
      setVisible(el.pidSection, false);
      return;
    }

    var minV = 0, maxV = 0;
    var keys = [];
    if (hasP) keys.push('p');
    if (hasI) keys.push('i');
    if (hasD) keys.push('d');
    for (var i = 0; i < rows.length; i++) {
      for (var k = 0; k < keys.length; k++) {
        var v = rows[i][keys[k]];
        if (v === null || v === undefined || !isFinite(v)) continue;
        if (v < minV) minV = v;
        if (v > maxV) maxV = v;
      }
    }
    var pad = Math.max(1, (maxV - minV) * 0.15);
    var series = [];
    if (hasP) series.push({ key: 'p', color: '#1d4ed8', width: 1.8 });
    if (hasI) series.push({ key: 'i', color: '#0f766e', width: 1.8 });
    if (hasD) series.push({ key: 'd', color: '#b45309', width: 1.8 });

    var svg = buildAxisSvg({
      rows: rows,
      title: 'PID 原始分量 P / I / D 时间曲线',
      desc: '仅显示原始 P/I/D 分量，不合成最终 PID 输出',
      yMin: minV - pad,
      yMax: maxV + pad,
      yDigits: 2,
      yUnitLabel: 'PID 分量原始值',
      refLines: [{ value: 0, color: '#64748b', dash: '4,4', label: '0' }],
      series: series
    });
    el.pidChartContainer.appendChild(svg);
    setVisible(el.pidSection, true);
  }

  function renderSampleTable() {
    clearNode(el.sampleThead);
    clearNode(el.sampleTbody);
    var p = state.primary;
    if (!p) {
      setVisible(el.tableSection, false);
      return;
    }
    var rows = p.dataset.rows;
    var eventsOnly = el.filterEventsOnly.checked;
    var filtered = [];
    for (var i = 0; i < rows.length; i++) {
      var r = rows[i];
      var isEvent = r.lineLost === true || r.stop === true || r.leftAtLimit === true || r.rightAtLimit === true;
      if (!eventsOnly || isEvent) filtered.push(r);
    }

    var cols = [
      'line', 'timeMs(ms)', 'raw', 'filt', 'phase', 'error',
      'leftPwm', 'rightPwm', 'stop', '标记'
    ];
    var hRow = createEl('tr');
    for (var ci = 0; ci < cols.length; ci++) {
      hRow.appendChild(createEl('th', null, cols[ci]));
    }
    el.sampleThead.appendChild(hRow);

    var showCount = Math.min(filtered.length, MAX_TABLE_ROWS);
    for (var ri = 0; ri < showCount; ri++) {
      var row = filtered[ri];
      var cls = [];
      if (row.stop === true) cls.push('row-stop');
      else if (row.lineLost === true) cls.push('row-lost');
      if (row.leftAtLimit === true || row.rightAtLimit === true) cls.push('row-limit');

      var tr = createEl('tr', cls.join(' '));
      tr.appendChild(createEl('td', null, row.line));
      tr.appendChild(createEl('td', null, row.timeMs));
      tr.appendChild(createEl('td', row.rawPattern === null ? 'is-na' : null, formatHex(row.rawPattern)));
      tr.appendChild(createEl('td', row.filteredPattern === null ? 'is-na' : null, formatHex(row.filteredPattern)));
      tr.appendChild(createEl('td', row.phase === null ? 'is-na text-left' : 'text-left',
        row.phase === null ? '不可得' : (row.phase + ':' + (row.phaseName || ''))));
      tr.appendChild(createEl('td', row.error === null ? 'is-na' : null,
        row.error === null ? '不可得' : row.error));
      tr.appendChild(createEl('td', row.leftPwm === null ? 'is-na col-pwm' : 'col-pwm',
        row.leftPwm === null ? '不可得' : row.leftPwm));
      tr.appendChild(createEl('td', row.rightPwm === null ? 'is-na col-pwm' : 'col-pwm',
        row.rightPwm === null ? '不可得' : row.rightPwm));
      tr.appendChild(createEl('td', row.stopReason === null ? 'is-na' : null,
        row.stopReason === null ? '不可得' : row.stopReason));

      var flags = [];
      if (row.lineLost === true) flags.push('丢线候选');
      if (row.stop === true) flags.push('停车');
      if (row.leftAtLimit === true) flags.push('L上限');
      if (row.rightAtLimit === true) flags.push('R上限');
      tr.appendChild(createEl('td', 'text-left', flags.length ? flags.join(' ') : '-'));
      el.sampleTbody.appendChild(tr);
    }

    el.tableCountLabel.textContent = filtered.length > MAX_TABLE_ROWS
      ? ('显示前 ' + MAX_TABLE_ROWS + ' / ' + filtered.length + ' 行')
      : ('共 ' + filtered.length + ' / ' + rows.length + ' 行');

    setVisible(el.tableSection, true);
  }

  function renderCompare() {
    clearNode(el.compareThead);
    clearNode(el.compareTbody);

    var a = state.primary;
    var b = state.compare;
    if (!a || !b) {
      setVisible(el.compareTableWrap, false);
      if (!a && !b) {
        el.compareStatus.className = 'status-box';
        el.compareStatus.textContent = '先加载主文件 (A)，再选择对比文件 (B) 查看可比指标差值 (B - A)。';
      } else if (!a) {
        el.compareStatus.className = 'status-box is-warn';
        el.compareStatus.textContent = '对比文件 B 已加载（' + b.name + '），请先在上方加载主文件 A。';
      } else {
        el.compareStatus.className = 'status-box';
        el.compareStatus.textContent = '主文件 A 已就绪（' + a.name + '），可选择对比文件 B。';
      }
      return;
    }

    el.compareStatus.className = 'status-box is-ok';
    el.compareStatus.textContent = '对比：A = ' + a.name + ' (' + a.dataset.schema + ')  vs  B = ' +
      b.name + ' (' + b.dataset.schema + ')。A 来源：' + SOURCE_LABELS[el.primarySourceClass.value] +
      '；B 来源：' + SOURCE_LABELS[el.compareSourceClass.value] +
      '。控制指标仅比较同类数据；调参判断还需统一路线、采样及速度条件。';

    var hRow = createEl('tr');
    var headers = ['指标', 'A: ' + a.name, 'B: ' + b.name, '差值 (B - A)', '说明'];
    for (var hi = 0; hi < headers.length; hi++) hRow.appendChild(createEl('th', null, headers[hi]));
    el.compareThead.appendChild(hRow);

    for (var i = 0; i < COMPARE_METRICS.length; i++) {
      var m = COMPARE_METRICS[i];
      var va = a.summary[m.key];
      var vb = b.summary[m.key];
      var bothOk = Number.isFinite(va) && Number.isFinite(vb);
      var compatible = m.key === 'sampleCount' || m.key === 'durationMs' ||
        (a.dataset.kind === b.dataset.kind && el.primarySourceClass.value === el.compareSourceClass.value);
      var tr = createEl('tr');
      tr.appendChild(createEl('td', 'text-left', m.label));
      tr.appendChild(createEl('td', va === null ? 'is-na' : null, formatNumber(va, m.digits)));
      tr.appendChild(createEl('td', vb === null ? 'is-na' : null, formatNumber(vb, m.digits)));

      if (bothOk && compatible) {
        var diff = vb - va;
        var diffText = (diff > 0 ? '+' : '') + formatNumber(diff, m.digits);
        var dCls = diff > 0 ? 'delta-pos' : (diff < 0 ? 'delta-neg' : null);
        tr.appendChild(createEl('td', dCls, diffText));
        tr.appendChild(createEl('td', 'text-left', '描述性差值'));
      } else {
        tr.appendChild(createEl('td', 'is-na', '不可比'));
        tr.appendChild(createEl('td', 'text-left is-na', bothOk ? '格式类型或来源不同' : '存在缺失字段'));
      }
      el.compareTbody.appendChild(tr);
    }

    setVisible(el.compareTableWrap, true);
  }

  function renderPrimary() {
    if (!state.primary) {
      el.primaryStatus.className = 'status-box';
      el.primaryStatus.textContent = '请选择一个项目 CSV 文件（例如 Build/replay-output.csv、tests/course-demo.csv 或 Trace 导出）。';
      setVisible(el.primaryBadges, false);
      setVisible(el.primaryGuidance, false);
      setVisible(el.primaryWarnings, false);
      setVisible(el.summarySection, false);
      setVisible(el.timelineSection, false);
      setVisible(el.pwmSection, false);
      setVisible(el.pidSection, false);
      setVisible(el.tableSection, false);
      renderCompare();
      return;
    }

    var p = state.primary;
    var warnStatus = p.dataset.kind !== 'replay-output' || p.isKnownDemo || p.hasSimComment || p.dataset.warnings.length > 0;
    el.primaryStatus.className = warnStatus ? 'status-box is-warn' : 'status-box is-ok';
    el.primaryStatus.textContent = '已加载：' + p.name + '（' + p.summary.sampleCount + ' 行，时长 ' +
      p.summary.durationMs + ' ms，schema: ' + p.dataset.schema + '）';

    renderProvenanceBadges();
    renderSummary();
    renderErrorChart();
    renderPwmChart();
    renderPidChart();
    renderSampleTable();
    renderCompare();
  }

  function loadCsvFile(file, isPrimary) {
    var errTarget = isPrimary ? el.primaryError : el.compareError;
    var loadKey = isPrimary ? 'primaryLoad' : 'compareLoad';
    var sequence = ++state[loadKey];
    hideError(errTarget);
    if (!file) return;

    if (typeof window.Diagnostics === 'undefined' || typeof window.Diagnostics.parseCsv !== 'function') {
      showError(errTarget, '加载失败', new Error('未找到 Diagnostics 核心（请确认同目录存在 analysis.js）'));
      return;
    }

    file.text().then(function (text) {
      if (sequence !== state[loadKey]) return;
      try {
        var dataset = window.Diagnostics.parseCsv(text);
        var summary = window.Diagnostics.summarize(dataset);
        var entry = {
          name: file.name,
          dataset: dataset,
          summary: summary,
          isKnownDemo: isKnownDemoName(file.name),
          hasSimComment: hasSimulatedComment(text),
          period: computePeriodStats(dataset.rows)
        };
        if (isPrimary) {
          state.primary = entry;
          el.primarySourceClass.value = entry.isKnownDemo || entry.hasSimComment ? 'demo-sim' : 'unspecified';
          renderPrimary();
        } else {
          state.compare = entry;
          el.compareSourceClass.value = entry.isKnownDemo || entry.hasSimComment ? 'demo-sim' : 'unspecified';
          renderCompare();
        }
      } catch (parseErr) {
        showError(errTarget, 'CSV 解析失败（已隔离，未改动现有视图）', parseErr);
      }
    }).catch(function (readErr) {
      if (sequence === state[loadKey]) showError(errTarget, '文件读取失败', readErr);
    });
  }

  function init() {
    el.primaryFile = byId('primary-file');
    el.primarySourceClass = byId('primary-source-class');
    el.clearPrimaryBtn = byId('clear-primary-btn');
    el.primaryStatus = byId('primary-status');
    el.primaryError = byId('primary-error');
    el.primaryBadges = byId('primary-badges');
    el.primaryGuidance = byId('primary-guidance');
    el.primaryWarnings = byId('primary-warnings');

    el.summarySection = byId('summary-section');
    el.summarySchemaNote = byId('summary-schema-note');
    el.metricsGrid = byId('metrics-grid');

    el.timelineSection = byId('timeline-section');
    el.errorChartContainer = byId('error-chart-container');
    el.errorChartCaption = byId('error-chart-caption');

    el.pwmSection = byId('pwm-section');
    el.pwmChartContainer = byId('pwm-chart-container');
    el.pwmChartCaption = byId('pwm-chart-caption');

    el.pidSection = byId('pid-section');
    el.pidChartContainer = byId('pid-chart-container');

    el.tableSection = byId('table-section');
    el.filterEventsOnly = byId('filter-events-only');
    el.tableCountLabel = byId('table-count-label');
    el.sampleThead = byId('sample-thead');
    el.sampleTbody = byId('sample-tbody');

    el.compareFile = byId('compare-file');
    el.compareSourceClass = byId('compare-source-class');
    el.clearCompareBtn = byId('clear-compare-btn');
    el.compareStatus = byId('compare-status');
    el.compareError = byId('compare-error');
    el.compareTableWrap = byId('compare-table-wrap');
    el.compareThead = byId('compare-thead');
    el.compareTbody = byId('compare-tbody');

    el.primaryFile.addEventListener('change', function () {
      var f = el.primaryFile.files && el.primaryFile.files[0];
      loadCsvFile(f, true);
    });
    el.primarySourceClass.addEventListener('change', function () {
      if (state.primary) renderProvenanceBadges();
      renderCompare();
    });
    el.clearPrimaryBtn.addEventListener('click', function () {
      state.primaryLoad++;
      state.primary = null;
      el.primaryFile.value = '';
      el.primarySourceClass.value = 'unspecified';
      hideError(el.primaryError);
      renderPrimary();
    });
    el.filterEventsOnly.addEventListener('change', function () {
      renderSampleTable();
    });

    el.compareFile.addEventListener('change', function () {
      var f = el.compareFile.files && el.compareFile.files[0];
      loadCsvFile(f, false);
    });
    el.compareSourceClass.addEventListener('change', renderCompare);
    el.clearCompareBtn.addEventListener('click', function () {
      state.compareLoad++;
      state.compare = null;
      el.compareFile.value = '';
      el.compareSourceClass.value = 'unspecified';
      hideError(el.compareError);
      renderCompare();
    });

    renderPrimary();
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
