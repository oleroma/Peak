// Turns the pictures of shapes.js and the title into threads for the start screen: Content/Menu/Threads.bin.
//   node Tools/menu/bake.js <Antonio SemiBold as woff2 or ttf>
// Layout, little endian: "THRD", then 16 bit numbers: pictures, threads, rows, letters' strands, letters' rows.
// Every picture: threads x rows of { int16 place across, -32767 to 32767; uint8 light; uint8 cut before the next row }.
// The title: strands x rows of { uint8 how much of the letter is there }.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');

const PICTURES = ['bird', 'whale', 'wheat', 'city', 'mountain', 'wave', 'tree', 'river']; // front and side in turn
const THREADS = 640, ROWS = 110, STRANDS = 440, LETTER_ROWS = 190;

(async () => {
	const browser = await chromium.launch(), page = await browser.newPage();
	const face = fs.readFileSync(process.argv[2]).toString('base64');
	await page.setContent(`<style>@font-face{font-family:T;src:url(data:font/ttf;base64,${face})}</style><p style="font-family:T">O</p>`);
	await page.addScriptTag({ path: path.join(__dirname, 'shapes.js') });
	const made = await page.evaluate(async ({ PICTURES, THREADS, ROWS, STRANDS, LETTER_ROWS }) => {
		const Q = 400, out = [];
		const kv = document.createElement('canvas');
		kv.width = kv.height = Q;
		const kc = kv.getContext('2d', { willReadFrequently: true });
		for (const name of PICTURES) {
			// Every part keeps its own threads, as many as it has ink, so that none jumps from one part to another.
			const seen = SHAPES[name].map(paint => {
				kc.clearRect(0, 0, Q, Q); kc.save(); paint(kc); kc.restore();
				const d = kc.getImageData(0, 0, Q, Q).data, rows = [];
				let n = 0;
				for (let m = 0; m < ROWS; m++) {
					const y = Math.min(Q - 1, Math.round(m / (ROWS - 1) * (Q - 1))), r = [];
					for (let x = 0; x < Q; x++) if (d[(y * Q + x) * 4 + 3] > 120) r.push(x);
					n += r.length; rows.push([r, y]);
				}
				return { d, rows, n: Math.pow(n, .8) };
			});
			const all = seen.reduce((a, p) => a + p.n, 0), X = new Array(THREADS * ROWS).fill(0), A = X.slice(), B = X.slice();
			let from = 0, sum = 0;
			seen.forEach((p, part) => {
				sum += p.n;
				const to = part === seen.length - 1 ? THREADS : Math.round(sum / all * THREADS);
				for (let s = from; s < to; s++) {
					const u = (s - from + .5) / (to - from);
					let last = null;
					for (let m = 0; m < ROWS; m++) {
						const [r, y] = p.rows[m], i = s * ROWS + m;
						if (r.length) {
							const at = u * r.length, x = r[Math.min(r.length - 1, at | 0)] + (at % 1) * .9;
							X[i] = x / Q * 2 - 1;
							A[i] = (.07 + 1.1 * Math.pow(p.d[(y * Q + Math.floor(x)) * 4] / 255, 1.7)) * (.12 + .88 * Math.min(1.25, Math.pow(r.length / ((to - from) * Q / 400 * .42 * 860 / THREADS), .85)));
							if (last === null) for (let k = 0; k < m; k++) X[s * ROWS + k] = X[i];
							else if (Math.abs(x - last) > 11) B[i - 1] = 1;
							last = x;
						} else { X[i] = last === null ? 0 : last / Q * 2 - 1; A[i] = 0; if (m) B[i - 1] = 1; }
					}
				}
				from = to;
			});
			out.push({ X, A, B });
		}
		await document.fonts.ready; await document.fonts.load('100px T');
		const k = document.createElement('canvas'), c = k.getContext('2d', { willReadFrequently: true });
		k.width = STRANDS * 4; k.height = LETTER_ROWS * 4;
		c.font = '100px T'; c.letterSpacing = '9px';
		const m = c.measureText('OFF KILTER'), wide = m.actualBoundingBoxRight + m.actualBoundingBoxLeft, high = m.actualBoundingBoxAscent + m.actualBoundingBoxDescent;
		c.setTransform(k.width / wide, 0, 0, k.height / high, 0, 0); c.fillStyle = '#fff';
		c.fillText('OFF KILTER', m.actualBoundingBoxLeft, m.actualBoundingBoxAscent);
		const d = c.getImageData(0, 0, k.width, k.height).data, title = [];
		for (let s = 0; s < STRANDS; s++) for (let r = 0; r < LETTER_ROWS; r++) {
			let v = 0;
			for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) v += d[((r * 4 + y) * k.width + s * 4 + x) * 4 + 3];
			title.push(Math.round(v / 16));
		}
		return { out, title, shape: wide / high };
	}, { PICTURES, THREADS, ROWS, STRANDS, LETTER_ROWS });
	await browser.close();
	const head = Buffer.alloc(14);
	head.write('THRD'); [PICTURES.length, THREADS, ROWS, STRANDS, LETTER_ROWS].forEach((v, i) => head.writeUInt16LE(v, 4 + i * 2));
	const parts = [head];
	for (const { X, A, B } of made.out) {
		const b = Buffer.alloc(X.length * 4);
		X.forEach((x, i) => { b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, x)) * 32767), i * 4); b[i * 4 + 2] = Math.round(Math.min(1.6, A[i]) / 1.6 * 255); b[i * 4 + 3] = B[i]; });
		parts.push(b);
	}
	parts.push(Buffer.from(made.title));
	const file = path.join(__dirname, '../../Content/Menu/Threads.bin');
	fs.writeFileSync(file, Buffer.concat(parts));
	console.log(file, fs.statSync(file).size, 'title', made.shape.toFixed(3), 'times as wide as high');
})();
