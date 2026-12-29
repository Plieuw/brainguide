// SPDX-License-Identifier: GPL-3.0-only
export const PROGRAM_SIZE = 262208;
export const DATA_LIMIT = 0x1c0000;
const hashOK = (s) => typeof s === 'string' && /^[a-f0-9]{64}$/.test(s);
export async function digest(bytes) {
  return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)),
    v => v.toString(16).padStart(2, '0')).join('');
}
export async function matches(bytes, entry) {
  return !!entry && hashOK(entry.sha256) && bytes.length === entry.size &&
    await digest(bytes) === entry.sha256;
}
export function ready(manifest, stockVerified, firmwareVerified, browser, consent, busy) {
  const hasHashes = hashOK(manifest?.stock?.data?.sha256) && hashOK(manifest?.stock?.program?.sha256);
  const restore = !busy && browser && hasHashes && stockVerified;
  return {restore, install: restore && manifest?.installApproved === true &&
    firmwareVerified && consent};
}
export function validPair(data, program) {
  return data instanceof Uint8Array && program instanceof Uint8Array &&
    data.length > 0 && data.length <= DATA_LIMIT && data.length % 4 === 0 &&
    program.length === PROGRAM_SIZE;
}
