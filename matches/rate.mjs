// Estimates the engine's rating from its games against rated opponents.
//   node matches/rate.mjs games.pgn
// Finds the rating that best explains every result, then repeats that for 2,000
// random re-draws of the same games to see how much luck could change it. The two
// games of an opening are drawn together, since they aren't independent.
import fs from 'node:fs';

const ratings = {  // CCRL Blitz, as listed in each project's own README.
  'Minimal-0.4.1': 1816, 'Blunder-5.0.0': 2080, 'Minimal-0.5': 2217, 'Blunder-7.2.0': 2425, 'Minimal-0.6': 2443,
};

const pairs = new Map();
for (const game of fs.readFileSync(process.argv[2], 'utf8').split(/(?=^\[Event )/m)) {
  const tag = (name) => game.match(new RegExp(`^\\[${name} "(.*?)"`, 'm'))?.[1];
  if (!tag('Result') || tag('Result') === '*') continue;
  const isWhite = tag('White') === 'Lizardo';
  const opponent = isWhite ? tag('Black') : tag('White');
  if (!(opponent in ratings)) throw new Error(`no rating for ${opponent}`);
  const forWhite = { '1-0': 1, '0-1': 0, '1/2-1/2': 0.5 }[tag('Result')];
  const key = `${opponent} ${tag('FEN')}`;
  if (!pairs.has(key)) pairs.set(key, []);
  pairs.get(key).push({ opponent, score: isWhite ? forWhite : 1 - forWhite });
}

const expected = (own, other) => 1 / (1 + 10 ** ((other - own) / 400));

/// The rating at which the expected total equals the real one.
function rate(games) {
  const total = games.reduce((sum, g) => sum + g.score, 0);
  let low = 0, high = 4000;
  while (high - low > 0.01) {
    const middle = (low + high) / 2;
    if (games.reduce((sum, g) => sum + expected(middle, ratings[g.opponent]), 0) < total) low = middle;
    else high = middle;
  }
  return low;
}

const all = [...pairs.values()], games = all.flat(), rating = rate(games);
for (const [opponent, theirs] of Object.entries(ratings)) {
  const own = games.filter((g) => g.opponent === opponent);
  if (own.length === 0) continue;
  const count = (score) => own.filter((g) => g.score === score).length;
  const score = own.reduce((sum, g) => sum + g.score, 0) / own.length;
  console.log(`${opponent} (${theirs}): won ${count(1)}, drew ${count(0.5)}, lost ${count(0)}: ` +
    `${(100 * score).toFixed(1)}%, expected ${(100 * expected(rating, theirs)).toFixed(1)}%, alone says ${Math.round(rate(own))}`);
}

let seed = 1;  // Always the same "random" numbers, so the output can be repeated.
const random = () => (seed = (seed * 48271) % 2147483647) / 2147483647;
const redrawn = Array.from({ length: 2000 }, () =>
  rate(Array.from({ length: all.length }, () => all[Math.floor(random() * all.length)]).flat())).sort((a, b) => a - b);
console.log(`Rating: ${Math.round(rating)}, 95% between ${Math.round(redrawn[50])} and ${Math.round(redrawn[1949])}, from ${games.length} games`);
