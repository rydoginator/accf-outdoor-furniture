// Local Node entry point for the QC portal. Python retains the SQLite backend.
const http = require('node:http');
const net = require('node:net');
const path = require('node:path');
const { spawn } = require('node:child_process');

const publicPort = Number(process.env.PORT || 8765);
const python = process.env.PYTHON || 'python';
const app = path.join(__dirname, 'app.py');

function freePort() {
  return new Promise((resolve, reject) => {
    const probe = net.createServer();
    probe.once('error', reject);
    probe.listen(0, '127.0.0.1', () => {
      const port = probe.address().port;
      probe.close(() => resolve(port));
    });
  });
}

function ready(port, child) {
  return new Promise((resolve, reject) => {
    let attempts = 0;
    const check = () => {
      if (child.exitCode !== null) return reject(new Error('QC database backend exited'));
      const request = http.get({ hostname: '127.0.0.1', port, path: '/api/revisions' }, response => {
        response.resume();
        if (response.statusCode === 200) resolve();
        else retry();
      });
      request.on('error', retry);
    };
    const retry = () => {
      if (++attempts >= 50) reject(new Error('QC database backend did not start'));
      else setTimeout(check, 100);
    };
    check();
  });
}

async function main() {
  if (!Number.isInteger(publicPort) || publicPort < 1 || publicPort > 65535) {
    throw new Error('PORT must be a TCP port from 1 to 65535');
  }
  const backendPort = await freePort();
  const backend = spawn(python, [app, 'serve', '--port', String(backendPort)], {
    cwd: path.dirname(app),
    windowsHide: true,
    stdio: ['ignore', 'pipe', 'pipe'],
  });
  backend.stdout.on('data', data => process.stdout.write(data));
  backend.stderr.on('data', data => process.stderr.write(data));
  backend.on('error', error => console.error('Python backend:', error.message));
  try {
    await ready(backendPort, backend);
  } catch (error) {
    backend.kill();
    throw error;
  }

  const server = http.createServer((request, response) => {
    const upstream = http.request({
      hostname: '127.0.0.1', port: backendPort,
      path: request.url, method: request.method, headers: request.headers,
    }, result => {
      response.writeHead(result.statusCode, result.headers);
      result.pipe(response);
    });
    upstream.on('error', error => {
      if (!response.headersSent) response.writeHead(502, { 'Content-Type': 'text/plain' });
      response.end('QC database backend unavailable: ' + error.message);
    });
    request.pipe(upstream);
  });
  const stop = () => server.close(() => backend.kill());
  process.on('SIGINT', stop);
  process.on('SIGTERM', stop);
  server.on('error', error => { backend.kill(); console.error(error.message); process.exitCode = 1; });
  server.listen(publicPort, '127.0.0.1', () => {
    console.log(`QC portal: http://127.0.0.1:${publicPort}/`);
  });
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
