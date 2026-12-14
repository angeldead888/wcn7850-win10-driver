// Offline binary peer. No network, no disk payload.
const { createHash, randomBytes } = require('crypto')
const mode = process.argv[2]
const hash = createHash('sha256')
const size = 100000000
if (mode === 'ping') {
    process.stdout.write('time=110ms TTL=64\r\n')
    setTimeout(() => process.stdout.write('time=1ms TTL=64\r\n'.repeat(Number(process.argv[3]) - 1)), 120)
} else if (mode === 'refused') {
    console.error('ssh: connect to host 192.0.2.74 port 22: Connection refused')
    process.exitCode = 255
} else if (mode === 'up') {
    let n = 0
    process.stdin.on('data', chunk => { n += chunk.length; hash.update(chunk) })
    process.stdin.on('end', () => {
        if (n !== size) process.exitCode = 1
        console.error('WCN-SHA256=' + hash.digest('hex'))
    })
} else {
    const data = randomBytes(size)
    process.stdout.write(data)
    console.error('WCN-SHA256=' + (mode === 'bad' ? '0'.repeat(64) : hash.update(data).digest('hex')))
}
