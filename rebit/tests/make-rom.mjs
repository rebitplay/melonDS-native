#!/usr/bin/env node
/* Writes the generated test game: node make-rom.mjs <file.nds> [other|graphics]. "other" gives a second game. */
import { writeFileSync } from 'node:fs';
import { ndsTestRom } from './nds-test-rom.mjs';

const [file, kind] = process.argv.slice(2);
const rom = Buffer.from(ndsTestRom({ graphics: kind === 'graphics' }));
// Past the program: another file with another hash that runs the same.
if (kind === 'other') rom[rom.length - 1] ^= 0xff;
writeFileSync(file, rom);
