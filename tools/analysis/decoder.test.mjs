import assert from 'node:assert/strict';
import { test } from 'node:test';
import { TraceDecoder } from './decoder.mjs';

function uint(value) {
    const bytes = [];
    do {
        const next = value % 128;
        value = Math.floor(value / 128);
        bytes.push(next | (value ? 128 : 0));
    } while (value);
    return bytes;
}

function event(id, core, values = [], delta = 0) {
    const header = id < 128 ? [id | core * 64] : [(id & 127) | 128, (id >> 7) | core * 64];
    return [...header, ...(id >= 24 ? uint(values.length) : []), ...values, ...uint(delta)];
}

function init() {
    return [...Array(10).fill(0), ...event(10, 0),
        ...event(24, 0, [1000, 1000, 0, 0].flatMap(uint))];
}

test('partial chunks preserve task names, both cores, and nested ISR CPU exclusion', () => {
    const name = [...Buffer.from('worker')];
    const raw = Buffer.from([...init(),
        ...event(9, 1, [...uint(42), ...uint(6), name.length, ...name]),
        ...event(4, 1, uint(42)),
        ...event(2, 1, uint(7), 10),
        ...event(2, 1, uint(8), 5),
        ...event(3, 1, [], 3),
        ...event(3, 1, [], 2),
        ...event(5, 1, [], 10),
        ...event(4, 0, uint(43)),
        ...event(5, 0, [], 4),
    ]);
    const whole = new TraceDecoder();
    whole.feed(raw);
    const partial = new TraceDecoder();
    for (const byte of raw) partial.feed(Buffer.from([byte]));
    assert.deepEqual(partial.snapshot(), whole.snapshot());
    assert.equal(partial.tasks.get('task:42').name, 'worker');
    assert.equal(partial.tasks.get('task:42').milliseconds, 20);
    assert.equal(partial.tasks.get('irq:7').milliseconds, 7);
    assert.equal(partial.tasks.get('irq:8').milliseconds, 3);
    assert.deepEqual([...new Set(partial.segments.map(segment => segment.core))], [1, 0]);
});

test('overflow invalidates active intervals instead of inventing execution time', () => {
    const decoder = new TraceDecoder();
    decoder.feed(Buffer.from([...init(), ...event(4, 0, uint(42)),
        ...event(1, 0, uint(12), 10), ...event(5, 0, [], 100)]));
    assert.equal(decoder.dropped, 12);
    assert.equal(decoder.tasks.get('task:42').milliseconds, 0);
    assert.equal(decoder.snapshot().segments.length, 0);
    decoder.feed(Buffer.from(event(1, 0, uint(15), 1)));
    assert.equal(decoder.dropped, 15);
    assert.equal(decoder.overflowReports, 2);
});

test('length-prefixed extended events can arrive split without desynchronizing', () => {
    const decoder = new TraceDecoder();
    const raw = Buffer.from([...init(), ...event(512, 1, Array(200).fill(65), 5),
        ...event(4, 1, uint(42)), ...event(5, 1, [], 8)]);
    for (let index = 0; index < raw.length; index += 7) decoder.feed(raw.subarray(index, index + 7));
    assert.equal(decoder.tasks.get('task:42').milliseconds, 8);
    assert.equal(decoder.buffer.length, 0);
});

test('task and idle execution replace interrupt contexts after scheduler exit', () => {
    const decoder = new TraceDecoder();
    decoder.feed(Buffer.from([...init(), ...event(2, 0, uint(63)),
        ...event(2, 0, uint(57), 2), ...event(18, 0, [], 3),
        ...event(17, 0, [], 1), ...event(2, 0, uint(57), 10),
        ...event(18, 0, [], 3), ...event(4, 0, uint(42), 1),
        ...event(5, 0, [], 5)]));
    assert.equal(decoder.tasks.get('task:42').milliseconds, 5);
    assert.equal(decoder.tasks.get('task:idle0').milliseconds, 10);
    assert.equal(decoder.cores[0].irqs.length, 0);
});

test('saved captures retain early intervals for replay after the live window passes', () => {
    const decoder = new TraceDecoder();
    decoder.feed(Buffer.from([...init(), ...event(4, 0, uint(42)),
        ...event(5, 0, [], 10), ...event(0, 0, [], 60000)]));
    assert.equal(decoder.snapshot().segments.length, 0);
    const replay = decoder.snapshot({ end: 20, window: 10 });
    assert.equal(replay.duration, 60010);
    assert.equal(replay.now, 20);
    assert.deepEqual(replay.segments, [{ key: 'task:42', core: 0, start: 0, end: 10 }]);
});
