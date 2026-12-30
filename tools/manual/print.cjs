// SPDX-License-Identifier: GPL-3.0-only
// Prints build/manual.html to docs/manual.pdf. Fails when a page overflows.
const {chromium} = require('playwright'), path = require('path');
(async () => {
  const root = path.resolve(__dirname, '../..'), b = await chromium.launch(), p = await b.newPage();
  await p.goto('file://' + root + '/build/manual.html');
  const bad = await p.evaluate(() => [...document.querySelectorAll('.page')].map((e, i) => {
    const pad = e.className.includes('cover') ? 0 : 34, box = e.getBoundingClientRect();
    const low = Math.max(...[...e.querySelectorAll('*:not(.foot)')].map(x => x.getBoundingClientRect().bottom)) - box.top;
    return low > box.height - pad ? `page ${i + 1}: ${Math.round(low)} of ${Math.round(box.height - pad)}` : 0;
  }).filter(Boolean));
  await p.pdf({path: root + '/docs/manual.pdf', preferCSSPageSize: true, printBackground: true, tagged: true, outline: true});
  await b.close();
  if (bad.length) { console.error('Too long: ' + bad.join('; ')); process.exit(1); }
})();
