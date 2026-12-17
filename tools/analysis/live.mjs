import { createServer } from 'node:http';
import { open, readFile, stat } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { TraceDecoder } from './decoder.mjs';

const [source, portText = '8765'] = process.argv.slice(2);
const port = Number(portText);
if (!source || !Number.isInteger(port) || port < 1 || port > 65535) {
    console.error('Usage: node tools/analysis/live.mjs TRACE.svraw [PORT]');
    process.exit(2);
}
const page = await readFile(fileURLToPath(new URL('./live.html', import.meta.url)));
const decoder = new TraceDecoder();
let offset = 0;
let error = null;
let lastData = 0;
let reading = false;
const timer = setInterval(async () => {
    if (reading || error) return;
    reading = true;
    let file;
    try {
        const info = await stat(source);
        if (info.size < offset) throw new Error('Trace file was truncated; restart the viewer');
        if (info.size > offset) {
            file = await open(source, 'r');
            const buffer = Buffer.alloc(Math.min(info.size - offset, 1024 * 1024));
            const { bytesRead } = await file.read(buffer, 0, buffer.length, offset);
            decoder.feed(buffer.subarray(0, bytesRead));
            offset += bytesRead;
            lastData = Math.min(Date.now(), info.mtimeMs);
        }
    } catch (failure) {
        if (failure.code !== 'ENOENT') {
            error = failure.message;
            console.error(failure);
        }
    } finally {
        if (file) await file.close();
        reading = false;
    }
}, 100);

const server = createServer((request, response) => {
    const url = new URL(request.url, 'http://127.0.0.1');
    response.setHeader('Cache-Control', 'no-store');
    if (url.pathname === '/') {
        response.setHeader('Content-Type', 'text/html; charset=utf-8');
        response.end(page);
    } else if (url.pathname === '/data') {
        response.setHeader('Content-Type', 'application/json');
        const end = url.searchParams.has('end') ? Number(url.searchParams.get('end')) : undefined;
        const window = url.searchParams.has('window') ? Number(url.searchParams.get('window')) : 5000;
        if ((end !== undefined && (!Number.isFinite(end) || end < 0)) ||
            !Number.isFinite(window) || window <= 0 || window > 5000) {
            response.writeHead(400);
            response.end(JSON.stringify({ error: 'Invalid timeline end or window (milliseconds)' }));
            return;
        }
        response.end(JSON.stringify({
            ...decoder.snapshot({ end, window }), bytes: offset, error,
            live: lastData > 0 && Date.now() - lastData < 3000,
        }));
    } else {
        response.writeHead(404);
        response.end('Not found');
    }
});
server.listen(port, '127.0.0.1', () => {
    console.log(`Task timeline: http://127.0.0.1:${port}/`);
    console.log(`Reading actual trace bytes from ${source}`);
});
server.on('error', failure => {
    console.error(failure);
    clearInterval(timer);
    process.exitCode = 1;
});
for (const signal of ['SIGTERM', 'SIGINT']) {
    process.on(signal, () => {
        clearInterval(timer);
        server.close();
    });
}
