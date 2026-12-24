'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const D = require('../tools/diagnostics/analysis.js');

const read = (f) => fs.readFileSync(path.join(__dirname, f), 'utf8');
const OUT_HDR = 'time_ms,raw_hex,filtered_hex,phase,confidence,error,left_pwm,right_pwm,stop,p,i,d';
const TRACE_HDR = 'tick_ms,action,raw_hex,filt_hex,phase,err,l_pwm,r_pwm,stop,fault,rst,l_mms,r_mms,yaw_x10,dist_mm,vbat_mv';
const bad = (text, code, line) => assert.throws(() => D.parseCsv(text), (e) =>
  e.name === 'DiagnosticsError' && e.code === code && (line === undefined || e.line === line), text);

test('global export and contract exposed', () => {
  assert.equal(typeof D.parseCsv, 'function');
  assert.equal(typeof D.summarize, 'function');
  assert.equal(typeof globalThis.Diagnostics.parseCsv, 'function');
  assert.ok(D.CONTRACT.summarize.includes('stopCount'));
});

test('real fixture: tests/course-demo.csv is basic replay input', () => {
  const d = D.parseCsv(read('course-demo.csv'));
  assert.equal(d.kind, 'replay-input');
  assert.equal(d.schema, 'replay-input-basic');
  assert.deepEqual(d.fields, ['time_ms', 'pattern']);
  assert.ok(d.rows.length > 1);
  assert.equal(d.rows[0].timeMs, 0);
  assert.equal(d.rows[0].error, null);
  assert.equal(d.rows[0].leftPwm, null);
  assert.equal(d.rows[0].leftAtLimit, null);
  const s = D.summarize(d);
  assert.equal(s.sampleCount, d.rows.length);
  assert.equal(s.meanAbsoluteError, null);
  assert.equal(s.leftAtLimitCount, null);
  assert.equal(s.stopCount, null);
  assert.equal(typeof s.lineLostCount, 'number');
});

test('real fixture: tests/diag-replay-sample.csv is extended replay input with comments', () => {
  const d = D.parseCsv(read('diag-replay-sample.csv'));
  assert.equal(d.schema, 'replay-input-extended');
  assert.equal(d.rows[1].tickMs, 10);
  assert.equal(d.rows[1].timeMs, 10);
  assert.equal(d.rows[1].leftMmS, 120);
  assert.equal(d.rows[0].leftMmS, 0, 'zero speed stays 0');
  assert.equal(d.rows[0].p, null);
  assert.equal(d.rows[0].phase, null);
});

test('replay OUTPUT basic: normalization, limits, stop, lineLost', () => {
  const csv = '\uFEFF' + [OUT_HDR,
    '0,08,08,1,90,0,60,60,0,0.000,0.000,0.000',
    '',
    '# note',
    '10,18,18,1,80,-20,40,100,0,-2.000,0.000,0.500',
    '20,00,00,5,0,0,100,-100,0,0.000,0.000,0.000',
    '30,00,00,9,0,0,0,0,3,0.000,0.000,0.000'].join('\r\n') + '\r\n';
  const d = D.parseCsv(csv);
  assert.equal(d.kind, 'replay-output');
  assert.equal(d.rows.length, 4);
  assert.equal(d.rows[1].p, -2);
  assert.equal(d.rows[1].d, 0.5);
  assert.equal(d.rows[1].rightAtLimit, true);
  assert.equal(d.rows[1].leftAtLimit, false);
  assert.equal(d.rows[2].leftAtLimit, true);
  assert.equal(d.rows[2].rightAtLimit, true, 'abs(-100) is command limit');
  assert.equal(d.rows[2].phaseName, 'SEARCH');
  assert.equal(d.rows[2].lineLost, true);
  assert.equal(d.rows[0].lineLost, false);
  assert.equal(d.rows[3].stop, true);
  assert.equal(d.rows[3].phaseName, 'STOPPED');
  const s = D.summarize(d);
  assert.equal(s.sampleCount, 4);
  assert.equal(s.durationMs, 30);
  assert.equal(s.meanAbsoluteError, 5);
  assert.ok(Math.abs(s.rmsError - Math.sqrt(100)) < 1e-12);
  assert.equal(s.leftAtLimitCount, 1);
  assert.equal(s.rightAtLimitCount, 2);
  assert.equal(s.lineLostCount, 2);
  assert.equal(s.stopCount, 1);
  // steer = 0, -60, 200, 0 -> |60|,|260|,|200| mean
  assert.ok(Math.abs(s.outputVariation - 520 / 3) < 1e-9);
});

test('replay OUTPUT extended schema', () => {
  const hdr = 'time_ms,action,raw_hex,filtered_hex,phase,confidence,error,left_pwm,right_pwm,stop,p,i,d,left_mm_s,right_mm_s,yaw_x10,dist_mm,vbat_mv';
  const d = D.parseCsv(hdr + '\n0,1,08,08,1,90,0,60,60,0,0.000,0.000,0.000,0,0,0,0,7950\n10,1,18,18,1,90,5,50,60,0,1.5,0.0,0.0,100,110,2,3,7900\n');
  assert.equal(d.schema, 'replay-output-extended');
  assert.equal(d.rows[1].leftMmS, 100);
  assert.equal(d.rows[1].confidence, 90);
});

test('firmware Trace: no p/i/d, fault kept, uint32 tick wrap handled', () => {
  const csv = [TRACE_HDR,
    '4294967286,0,08,08,1,0,50,50,0,0,0,0,0,0,0,7900',
    '4294967295' + ',0,08,08,1,3,50,50,0,0,0,0,0,0,0,7900',
    '9,0,10,10,1,-4,100,40,0,2,0,0,0,0,0,7900',
    '19,0,00,00,9,0,0,0,2,0,1,0,0,0,0,7900'].join('\n');
  const d = D.parseCsv(csv);
  assert.equal(d.kind, 'trace');
  assert.equal(d.rows[0].p, null);
  assert.equal(d.rows[2].tickMs, 9);
  assert.deepEqual(d.rows.map((r) => r.timeMs), [0, 9, 19, 29]);
  assert.equal(d.rows[2].fault, 2);
  assert.equal(d.rows[1].fault, 0, 'zero fault is not missing');
  assert.ok(d.warnings.some((w) => /wrap/.test(w)));
  const s = D.summarize(d);
  assert.equal(s.durationMs, 29);
  assert.equal(s.leftAtLimitCount, 1);
  assert.equal(s.stopCount, 1);
});

test('summarize: single row and nulls stay distinct from zero', () => {
  const d = D.parseCsv('time_ms,pattern\n5,08\n');
  const s = D.summarize(d);
  assert.equal(s.durationMs, 0);
  assert.equal(s.lineLostCount, 0);
  assert.equal(s.outputVariation, null);
  assert.equal(s.rmsError, null);
});

test('rejects unsupported schema, empty and header-only input', () => {
  bad('', 'EMPTY');
  bad('\uFEFF\r\n# only comment\r\n', 'EMPTY');
  bad('time_ms,pattern\n', 'EMPTY');
  bad('# c\nfoo,bar\n1,2\n', 'UNSUPPORTED_SCHEMA', 2);
  bad('time_ms,pattern,action\n0,08,1\n', 'UNSUPPORTED_SCHEMA', 1);
  assert.throws(() => D.parseCsv(null), /string/);
  assert.throws(() => D.summarize({}), /parseCsv/);
});

test('rejects invalid rows with line numbers', () => {
  bad('time_ms,pattern\n0,08\n10\n', 'COLUMN_COUNT', 3);
  bad('time_ms,pattern\n0,08\n10,zz\n', 'BAD_VALUE', 3);
  bad('time_ms,pattern\n0,80\n', 'RANGE', 2);
  bad('time_ms,pattern\n0,\n', 'EMPTY_FIELD', 2);
  bad('time_ms,pattern\n-1,08\n', 'BAD_VALUE', 2);
  bad('time_ms,pattern\n4294967296,08\n', 'RANGE', 2);
  bad('time_ms,pattern\n"0",08\n', 'MALFORMED', 2);
  bad(OUT_HDR + '\n0,08,08,10,0,0,0,0,0,0,0,0\n', 'RANGE', 2);
  bad(OUT_HDR + '\n0,08,08,1,0,0,101,0,0,0,0,0\n', 'RANGE', 2);
  bad(OUT_HDR + '\n0,08,08,1,0,0,0,0,0,NaN,0,0\n', 'BAD_VALUE', 2);
  bad(OUT_HDR + '\n0,08,08,1,0,0,0,0,0,1e308,0,0\n', 'RANGE', 2);
  bad(OUT_HDR + '\n0,08,08,1,0,-101,0,0,0,0,0,0\n', 'RANGE', 2);
  bad(OUT_HDR + '\n0,08,08,1,0,0,0,0,256,0,0,0\n', 'RANGE', 2);
});

test('rejects duplicate, out-of-order and oversized-gap timing', () => {
  bad('time_ms,pattern\n0,08\n0,08\n', 'TIMING', 3);
  bad('time_ms,pattern\n10,08\n5,08\n', 'TIMING', 3);
  bad('time_ms,pattern\n10,08\n20,08\n15,08\n', 'TIMING', 4);
  bad('time_ms,pattern\n0,08\n51,08\n', 'TIMING', 3);
  bad(TRACE_HDR + '\n100,0,08,08,1,0,0,0,0,0,0,0,0,0,0,0\n90,0,08,08,1,0,0,0,0,0,0,0,0,0,0,0\n', 'TIMING', 3);
  // replay: wrap needs an actual small unsigned step; 0 after 100 is out-of-order
  bad('time_ms,pattern\n100,08\n0,08\n', 'TIMING', 3);
});

test('replay input accepts genuine wrap', () => {
  const d = D.parseCsv('time_ms,pattern\n4294967290,08\n4294967295,08\n4,08\n');
  assert.deepEqual(d.rows.map((r) => r.timeMs), [0, 5, 10]);
  assert.equal(d.warnings.length, 1);
});

test('firmware v0.3 Trace CSV export parses cleanly in diagnostics core', () => {
  const dumpedPath = path.join(__dirname, '..', 'Build', 'v03-firmware-trace.csv');
  if (fs.existsSync(dumpedPath)) {
    const csv = fs.readFileSync(dumpedPath, 'utf8');
    const d = D.parseCsv(csv);
    assert.equal(d.kind, 'trace');
    assert.equal(d.schema, 'trace');
    assert.ok(d.rows.length > 10);
    const s = D.summarize(d);
    assert.equal(s.sampleCount, d.rows.length);
    assert.ok(s.stopCount >= 1);
    assert.equal(d.rows[d.rows.length - 1].leftPwm, 0);
    assert.equal(d.rows[d.rows.length - 1].rightPwm, 0);
  } else {
    // CI Ubuntu job without MSVC Build/ artifact still verifies exact v0.3 firmware Trace format
    const sample = [
      TRACE_HDR,
      '5240,0,08,08,1,0,60,60,0,0,0,0,0,0,0,0',
      '5250,0,10,10,1,10,53,67,0,0,0,0,0,0,0,0',
      '6060,0,00,00,9,0,0,0,1,0,0,0,0,0,0,0'
    ].join('\r\n') + '\r\n';
    const d = D.parseCsv(sample);
    assert.equal(d.kind, 'trace');
    assert.equal(D.summarize(d).stopCount, 1);
  }
});
