/*
 * 离线诊断分析核心（无依赖）。浏览器中以普通 <script> 加载得到全局 Diagnostics，
 * Node 中以 CommonJS require 获取同一对象。
 *
 * 结果契约（同时以 Diagnostics.CONTRACT 暴露）：
 *   parseCsv(text) -> { kind, schema, fields, rows, warnings }
 *     kind    : 'replay-input' | 'replay-output' | 'trace'
 *     schema  : 'replay-input-basic' | 'replay-input-extended' |
 *               'replay-output-basic' | 'replay-output-extended' | 'trace'
 *     fields  : 表头列名数组（原样）
 *     rows[]  : 规范化行（缺失 = null，绝不等同于 0）
 *     warnings: 字符串数组（不致命的提示）
 *     无效输入抛出 Error，error.name === 'DiagnosticsError'，带 error.line（1 基）与 error.code。
 *   summarize(dataset) -> { sampleCount, durationMs, meanAbsoluteError, rmsError,
 *                           outputVariation, leftAtLimitCount, rightAtLimitCount,
 *                           lineLostCount, stopCount }   // 不可得字段为 null
 *
 * 语义说明：
 *   - timeMs 是相对首行的已流逝毫秒；uint32 硬件 tick 回绕（4294967295 -> 0）按无符号差值处理。
 *   - leftAtLimit/rightAtLimit：|PWM| === 100，仅表示“命令值到达上限”，
 *     不代表实测电机饱和，也不推断 PID 积分饱和；无 PWM 列时为 null。
 *   - lineLost：仅按传感器图样推断——滤波后图样（输入文件用原始图样）为 0x00，即“无传感器检测到线”；
 *     并非固件 Tracker 的丢线判定。无图样列时为 null。
 *   - stop：停车原因码 != 0。stopCount = 从“非停车”进入“停车”的次数（首行即停车也计 1 次）。
 *   - outputVariation：相邻行转向指令 (leftPwm - rightPwm) 的平均绝对变化；少于 2 个有效点为 null。
 *   - p/i/d 仅回放 OUTPUT 提供；Trace 与回放 INPUT 中为 null（不推断）。
 */
(function (root) {
  'use strict';

  var UINT32_MAX = 4294967295;
  var FLOAT32_MAX = 3.4028234663852886e38;
  var REPLAY_MAX_STEP_MS = 50;      // 与 tests/replay.c 一致：相邻 tick 间隔 1..50 ms
  var TRACE_MAX_STEP_MS = 60000;    // Trace 为停车后快照，允许更大间隔，但仍须单调
  var MAX_PHASE = 9;                // TrackingPhase: WAIT_LINE(0) .. STOPPED(9)
  var PWM_COMMAND_LIMIT = 100;

  var PHASE_NAMES = ['WAIT_LINE', 'FOLLOW', 'CROSS', 'BRANCH', 'GAP',
    'SEARCH', 'REACQUIRE', 'RECOVER', 'AMBIGUOUS', 'STOPPED'];

  var SCHEMAS = {
    'replay-input-basic': {
      kind: 'replay-input', maxStep: REPLAY_MAX_STEP_MS,
      cols: [['time_ms', 'time'], ['pattern', 'rawPattern']]
    },
    'replay-input-extended': {
      kind: 'replay-input', maxStep: REPLAY_MAX_STEP_MS,
      cols: [['time_ms', 'time'], ['pattern', 'rawPattern'], ['action', 'action'],
        ['left_mm_s', 'leftMmS'], ['right_mm_s', 'rightMmS'], ['yaw_x10', 'yawX10'],
        ['dist_mm', 'distMm'], ['vbat_mv', 'vbatMv']]
    },
    'replay-output-basic': {
      kind: 'replay-output', maxStep: REPLAY_MAX_STEP_MS,
      cols: [['time_ms', 'time'], ['raw_hex', 'rawPattern'], ['filtered_hex', 'filteredPattern'],
        ['phase', 'phase'], ['confidence', 'confidence'], ['error', 'error'],
        ['left_pwm', 'leftPwm'], ['right_pwm', 'rightPwm'], ['stop', 'stopReason'],
        ['p', 'p'], ['i', 'i'], ['d', 'd']]
    },
    'replay-output-extended': {
      kind: 'replay-output', maxStep: REPLAY_MAX_STEP_MS,
      cols: [['time_ms', 'time'], ['action', 'action'], ['raw_hex', 'rawPattern'],
        ['filtered_hex', 'filteredPattern'], ['phase', 'phase'], ['confidence', 'confidence'],
        ['error', 'error'], ['left_pwm', 'leftPwm'], ['right_pwm', 'rightPwm'],
        ['stop', 'stopReason'], ['p', 'p'], ['i', 'i'], ['d', 'd'],
        ['left_mm_s', 'leftMmS'], ['right_mm_s', 'rightMmS'], ['yaw_x10', 'yawX10'],
        ['dist_mm', 'distMm'], ['vbat_mv', 'vbatMv']]
    },
    'trace': {
      kind: 'trace', maxStep: TRACE_MAX_STEP_MS,
      cols: [['tick_ms', 'time'], ['action', 'action'], ['raw_hex', 'rawPattern'],
        ['filt_hex', 'filteredPattern'], ['phase', 'phase'], ['err', 'error'],
        ['l_pwm', 'leftPwm'], ['r_pwm', 'rightPwm'], ['stop', 'stopReason'],
        ['fault', 'fault'], ['rst', 'resetReason'], ['l_mms', 'leftMmS'],
        ['r_mms', 'rightMmS'], ['yaw_x10', 'yawX10'], ['dist_mm', 'distMm'],
        ['vbat_mv', 'vbatMv']]
    }
  };

  // 每个内部键的类型与范围
  var TYPES = {
    time: ['uint', 0, UINT32_MAX],
    rawPattern: ['hex'], filteredPattern: ['hex'],
    action: ['uint', 0, 255], phase: ['uint', 0, MAX_PHASE],
    confidence: ['uint', 0, 255], error: ['int', -100, 100],
    leftPwm: ['int', -100, 100], rightPwm: ['int', -100, 100],
    stopReason: ['uint', 0, 255], fault: ['uint', 0, 255], resetReason: ['uint', 0, 255],
    p: ['float'], i: ['float'], d: ['float'],
    leftMmS: ['int', -32768, 32767], rightMmS: ['int', -32768, 32767],
    yawX10: ['int', -32768, 32767], distMm: ['uint', 0, UINT32_MAX],
    vbatMv: ['uint', 0, 65535]
  };

  function fail(line, code, message) {
    var e = new Error((line ? 'line ' + line + ': ' : '') + message);
    e.name = 'DiagnosticsError';
    e.line = line || null;
    e.code = code;
    throw e;
  }

  function parseCell(text, key, line, colName) {
    var t = TYPES[key];
    var v;
    if (text === '') fail(line, 'EMPTY_FIELD', 'empty value in column "' + colName + '"');
    if (t[0] === 'hex') {
      if (!/^[0-9A-Fa-f]{1,2}$/.test(text)) fail(line, 'BAD_VALUE', 'column "' + colName + '" is not a 1-2 digit hex value: ' + text);
      v = parseInt(text, 16);
      if (v > 0x7F) fail(line, 'RANGE', 'column "' + colName + '" pattern ' + text + ' exceeds 0x7F (7 sensors)');
      return v;
    }
    if (t[0] === 'float') {
      if (!/^[+-]?\d+(\.\d+)?([eE][+-]?\d+)?$/.test(text)) fail(line, 'BAD_VALUE', 'column "' + colName + '" is not a finite number: ' + text);
      v = Number(text);
      if (!isFinite(v) || Math.abs(v) > FLOAT32_MAX) {
        fail(line, 'RANGE', 'column "' + colName + '" exceeds the firmware float range: ' + text);
      }
      return v;
    }
    if (!(t[0] === 'uint' ? /^\d+$/ : /^-?\d+$/).test(text)) {
      fail(line, 'BAD_VALUE', 'column "' + colName + '" is not an integer: ' + text);
    }
    v = Number(text);
    if (v < t[1] || v > t[2]) fail(line, 'RANGE', 'column "' + colName + '" value ' + text + ' outside ' + t[1] + '..' + t[2]);
    return v;
  }

  function detectSchema(fields) {
    var names = Object.keys(SCHEMAS);
    for (var n = 0; n < names.length; n++) {
      var cols = SCHEMAS[names[n]].cols;
      if (cols.length !== fields.length) continue;
      var ok = true;
      for (var c = 0; c < cols.length; c++) if (cols[c][0] !== fields[c]) { ok = false; break; }
      if (ok) return names[n];
    }
    return null;
  }

  function parseCsv(text) {
    if (typeof text !== 'string') fail(0, 'NOT_TEXT', 'CSV input must be a string');
    if (text.charCodeAt(0) === 0xFEFF) text = text.slice(1);
    var lines = text.split('\n');
    var fields = null, schemaName = null, schema = null;
    var rows = [], warnings = [];
    var prevTick = null, elapsed = 0, prevStop = 0, firstDataLine = null;

    for (var li = 0; li < lines.length; li++) {
      var lineNo = li + 1;
      var raw = lines[li];
      if (raw.charAt(raw.length - 1) === '\r') raw = raw.slice(0, -1);
      if (raw.indexOf('\r') !== -1) fail(lineNo, 'MALFORMED', 'stray carriage return');
      var trimmed = raw.trim();
      if (trimmed === '' || trimmed.charAt(0) === '#') continue;
      if (raw.indexOf('"') !== -1) fail(lineNo, 'MALFORMED', 'quoted fields are not supported');
      var cells = raw.split(',');
      for (var k = 0; k < cells.length; k++) cells[k] = cells[k].trim();

      if (!fields) {
        schemaName = detectSchema(cells);
        if (!schemaName) fail(lineNo, 'UNSUPPORTED_SCHEMA', 'unrecognized CSV header: ' + cells.join(','));
        schema = SCHEMAS[schemaName];
        fields = cells;
        continue;
      }
      if (cells.length !== fields.length) {
        fail(lineNo, 'COLUMN_COUNT', 'expected ' + fields.length + ' columns, got ' + cells.length);
      }
      var row = blankRow(lineNo);
      for (var c = 0; c < schema.cols.length; c++) {
        row[schema.cols[c][1]] = parseCell(cells[c], schema.cols[c][1], lineNo, schema.cols[c][0]);
      }
      var tick = row.time;
      delete row.time;
      row.tickMs = tick;
      if (prevTick !== null) {
        var delta = ((tick - prevTick) >>> 0);
        if (delta === 0) fail(lineNo, 'TIMING', 'duplicate timestamp ' + tick);
        if (delta > schema.maxStep) {
          fail(lineNo, 'TIMING', (tick < prevTick ? 'out-of-order timestamp ' : 'timestamp gap too large ') +
            tick + ' after ' + prevTick + ' (allowed step 1..' + schema.maxStep + ' ms)');
        }
        if (tick < prevTick) warnings.push('line ' + lineNo + ': uint32 tick wrap ' + prevTick + ' -> ' + tick);
        elapsed += delta;
      }
      prevTick = tick;
      row.timeMs = elapsed;
      finishRow(row, schema.kind);
      rows.push(row);
      if (firstDataLine === null) firstDataLine = lineNo;
    }

    if (!fields) fail(0, 'EMPTY', 'no CSV header found (empty input)');
    if (rows.length === 0) fail(0, 'EMPTY', 'dataset has a header but no data rows');
    return { kind: schema.kind, schema: schemaName, fields: fields, rows: rows, warnings: warnings };
  }

  function blankRow(line) {
    return {
      line: line, timeMs: null, tickMs: null, action: null,
      rawPattern: null, filteredPattern: null, phase: null, phaseName: null,
      confidence: null, error: null, leftPwm: null, rightPwm: null,
      stopReason: null, stop: null, fault: null, resetReason: null,
      p: null, i: null, d: null, lineLost: null,
      leftAtLimit: null, rightAtLimit: null,
      leftMmS: null, rightMmS: null, yawX10: null, distMm: null, vbatMv: null
    };
  }

  function finishRow(row, kind) {
    if (row.phase !== null) row.phaseName = PHASE_NAMES[row.phase];
    if (row.stopReason !== null) row.stop = row.stopReason !== 0;
    if (row.leftPwm !== null) row.leftAtLimit = Math.abs(row.leftPwm) === PWM_COMMAND_LIMIT;
    if (row.rightPwm !== null) row.rightAtLimit = Math.abs(row.rightPwm) === PWM_COMMAND_LIMIT;
    var pat = kind === 'replay-input' ? row.rawPattern : row.filteredPattern;
    if (pat !== null) row.lineLost = pat === 0;
  }

  function summarize(dataset) {
    if (!dataset || !Array.isArray(dataset.rows)) fail(0, 'BAD_DATASET', 'summarize expects a parseCsv() result');
    var rows = dataset.rows;
    if (rows.length === 0) fail(0, 'EMPTY', 'dataset has no rows');
    var n = 0, sumAbs = 0, sumSq = 0;
    var steerPrev = null, varSum = 0, varN = 0;
    var left = null, right = null, lost = null, stops = null, prevStop = false;
    for (var r = 0; r < rows.length; r++) {
      var row = rows[r];
      if (row.error !== null && row.error !== undefined) {
        n++; sumAbs += Math.abs(row.error); sumSq += row.error * row.error;
      }
      if (row.leftPwm !== null && row.rightPwm !== null) {
        var steer = row.leftPwm - row.rightPwm;
        if (steerPrev !== null) { varSum += Math.abs(steer - steerPrev); varN++; }
        steerPrev = steer;
      } else {
        steerPrev = null;
      }
      if (row.leftAtLimit !== null && row.leftAtLimit !== undefined) left = (left || 0) + (row.leftAtLimit ? 1 : 0);
      if (row.rightAtLimit !== null && row.rightAtLimit !== undefined) right = (right || 0) + (row.rightAtLimit ? 1 : 0);
      if (row.lineLost !== null && row.lineLost !== undefined) lost = (lost || 0) + (row.lineLost ? 1 : 0);
      if (row.stop !== null && row.stop !== undefined) {
        stops = stops || 0;
        if (row.stop && !prevStop) stops++;
        prevStop = row.stop;
      }
    }
    return {
      sampleCount: rows.length,
      durationMs: rows[rows.length - 1].timeMs - rows[0].timeMs,
      meanAbsoluteError: n ? sumAbs / n : null,
      rmsError: n ? Math.sqrt(sumSq / n) : null,
      outputVariation: varN ? varSum / varN : null,
      leftAtLimitCount: left,
      rightAtLimitCount: right,
      lineLostCount: lost,
      stopCount: stops
    };
  }

  var api = {
    parseCsv: parseCsv,
    summarize: summarize,
    PHASE_NAMES: PHASE_NAMES,
    CONTRACT: {
      parseCsv: '{kind, schema, fields, rows, warnings}; throws DiagnosticsError{line, code}',
      kinds: ['replay-input', 'replay-output', 'trace'],
      rowKeys: Object.keys(blankRow(0)),
      summarize: ['sampleCount', 'durationMs', 'meanAbsoluteError', 'rmsError', 'outputVariation',
        'leftAtLimitCount', 'rightAtLimitCount', 'lineLostCount', 'stopCount'],
      pwmAtLimit: 'abs(PWM) === 100 means command limit only; not measured saturation, not PID inference',
      missing: 'null, never 0'
    }
  };

  root.Diagnostics = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof globalThis !== 'undefined' ? globalThis : this);
