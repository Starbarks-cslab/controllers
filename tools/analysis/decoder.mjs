const incomplete = Symbol('incomplete');
const text = new TextDecoder('utf-8', { fatal: true });
const parameterCounts = [0, 1, 1, 0, 1, 0, 1, 2, 1, null, 0, 0, 1,
    2, null, 1, 1, 0, 0, 1, 0, 4, null, 0];

export class TraceDecoder {
    constructor() {
        this.buffer = Buffer.alloc(0);
        this.synced = false;
        this.frequency = 0;
        this.ticks = 0;
        this.events = 0;
        this.dropped = 0;
        this.overflowReports = 0;
        this.tasks = new Map();
        this.irqNames = new Map();
        this.segments = [];
        this.cores = Array.from({ length: 2 }, () => ({ task: null, irqs: [], active: null }));
    }

    feed(chunk) {
        this.buffer = Buffer.concat([this.buffer, chunk]);
        if (!this.synced) {
            const index = this.buffer.indexOf(Buffer.alloc(10));
            if (index < 0) {
                this.buffer = this.buffer.subarray(Math.max(0, this.buffer.length - 9));
                return;
            }
            this.buffer = this.buffer.subarray(index + 10);
            this.synced = true;
        }
        let consumed = 0;
        while (consumed < this.buffer.length) {
            let position = consumed;
            const byte = () => {
                if (position >= this.buffer.length) throw incomplete;
                return this.buffer[position++];
            };
            const uint = () => {
                let value = 0;
                for (let shift = 0; shift <= 28; shift += 7) {
                    const b = byte();
                    if (shift === 28 && b > 15) throw new Error('Invalid SystemView integer');
                    value += (b & 127) * 2 ** shift;
                    if (!(b & 128)) return value;
                }
                throw new Error('Invalid SystemView integer');
            };
            const string = () => {
                let length = byte();
                if (length === 255) length = byte() * 256 + byte();
                if (position + length > this.buffer.length) throw incomplete;
                const value = text.decode(this.buffer.subarray(position, position + length));
                position += length;
                return value;
            };
            try {
                const low = byte();
                const high = low & 128 ? byte() : null;
                const core = high === null ? (low >> 6) & 1 : (high >> 6) & 1;
                const id = high === null ? low & 63 : ((high & 63) * 128 + (low & 127));
                let end = null;
                if (id >= 24) {
                    const length = uint();
                    if (length > 16383) throw new Error('Invalid SystemView payload length');
                    end = position + length;
                    if (end > this.buffer.length) throw incomplete;
                }
                const values = [];
                if (id === 9) {
                    values.push(uint(), uint(), string());
                } else if (id === 14) {
                    values.push(string());
                } else if (id === 22) {
                    values.push(uint(), uint(), string());
                } else if (id === 24) {
                    values.push(uint(), uint(), uint(), uint());
                    if (position !== end) throw new Error('Invalid SystemView initialization');
                } else if (id < 24) {
                    for (let n = 0; n < parameterCounts[id]; n++) values.push(uint());
                }
                if (id === 14) {
                    const match = /^I#(\d+)=(.+)$/.exec(values[0]);
                    if (match) this.irqNames.set(Number(match[1]), match[2]);
                }
                if (end !== null) position = end;
                const delta = uint();
                this.onEvent(id, core, values, delta);
                consumed = position;
            } catch (error) {
                if (error !== incomplete) throw error;
                break;
            }
        }
        this.buffer = this.buffer.subarray(consumed);
        if (this.buffer.length > 65536) throw new Error('Incomplete SystemView packet exceeds limit');
    }

    onEvent(id, core, values, delta) {
        if (id === 10) {
            this.ticks = 0;
            this.segments = [];
            this.cores = Array.from({ length: 2 }, () => ({ task: null, irqs: [], active: null }));
            this.tasks.clear();
            this.events = 0;
            this.dropped = 0;
            this.overflowReports = 0;
        } else {
            this.ticks += delta;
        }
        this.events++;
        if (id === 24) this.frequency = values[0];
        if (id === 9) {
            const key = `task:${values[0]}`;
            const task = this.tasks.get(key) ?? { key, milliseconds: 0, switches: 0 };
            this.tasks.set(key, { ...task, name: values[2], priority: values[1] });
        }
        if (id === 1) {
            // This ESP-IDF encoder reports a cumulative counter, not a delta.
            this.dropped = values[0];
            this.overflowReports++;
            // Lost switches make both current contexts untrustworthy.
            for (let c = 0; c < 2; c++) {
                this.cores[c] = { task: null, irqs: [], active: null };
            }
            return;
        }
        const state = this.cores[core];
        switch (id) {
            case 2: state.irqs.push(values[0]); break;
            case 3: state.irqs.pop(); break;
            case 4:
                state.task = values[0];
                state.irqs = [];
                break;
            case 5: state.task = null; break;
            case 7:
                if (state.task === values[0]) state.task = null;
                break;
            case 17:
                state.task = `idle${core}`;
                state.irqs = [];
                break;
            case 18:
                state.irqs.pop();
                state.task = null;
                break;
            default: return;
        }
        const key = state.irqs.length ? `irq:${state.irqs.at(-1)}` :
            state.task === null ? null : `task:${state.task}`;
        if (state.active?.key === key) return;
        if (state.active && this.frequency) {
            const segment = {
                key: state.active.key, core,
                start: state.active.start / this.frequency * 1000,
                end: this.ticks / this.frequency * 1000,
            };
            if (segment.end > segment.start) {
                this.segments.push(segment);
                const task = this.tasks.get(segment.key);
                task.milliseconds += segment.end - segment.start;
            }
        }
        if (key !== null) {
            if (!this.tasks.has(key)) {
                this.tasks.set(key, {
                    key, name: key.startsWith('irq:') ?
                        `ISR ${this.irqNames.get(Number(key.slice(4))) ?? key.slice(4)}` :
                        key.startsWith('task:idle') ? `IDLE${core}` : key,
                    milliseconds: 0, switches: 0,
                });
            }
            this.tasks.get(key).switches++;
            state.active = { key, start: this.ticks };
        } else {
            state.active = null;
        }
    }

    snapshot({ end, window = 5000 } = {}) {
        const duration = this.frequency ? this.ticks / this.frequency * 1000 : 0;
        const now = end === undefined ? duration : Math.min(duration, Math.max(0, end));
        const start = Math.max(0, now - window);
        return {
            now, duration, events: this.events, dropped: this.dropped,
            overflowReports: this.overflowReports, frequency: this.frequency,
            tasks: [...this.tasks.values()],
            segments: [
                ...this.segments,
                ...this.cores.flatMap((state, core) => state.active && this.frequency ?
                    [{ key: state.active.key, core, start: state.active.start / this.frequency * 1000, end: duration }] : []),
            ].filter(segment => segment.end >= start && segment.start <= now),
        };
    }
}
