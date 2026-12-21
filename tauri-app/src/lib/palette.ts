/**
 * Calm, flat, editorial categorical palette (zero neon / zero glow).
 */
export const CATEGORICAL_HEX: string[] = [
  "#3B74D8", // Cobalt
  "#2E9E6F", // Sage Emerald
  "#D9822B", // Warm Ochre
  "#C95656", // Muted Coral
  "#7A68C8", // Soft Indigo
  "#24939E", // Deep Teal
  "#B86B4B", // Terracotta
  "#68983D", // Olive Green
  "#C05E8E", // Dusty Rose
  "#4E7DA8", // Steel Blue
  "#966B9D", // Muted Plum
  "#548F78", // Pine
];

export function hexToRgbNorm(hex: string): [number, number, number] {
  const clean = hex.replace("#", "");
  const num = parseInt(clean, 16);
  return [((num >> 16) & 255) / 255, ((num >> 8) & 255) / 255, (num & 255) / 255];
}

export const CATEGORICAL_RGB: Array<[number, number, number]> = CATEGORICAL_HEX.map(hexToRgbNorm);

export function colorForIndex(idx: number): string {
  const safe = ((idx % CATEGORICAL_HEX.length) + CATEGORICAL_HEX.length) % CATEGORICAL_HEX.length;
  return CATEGORICAL_HEX[safe];
}

export function rgbForIndex(idx: number): [number, number, number] {
  const safe = ((idx % CATEGORICAL_RGB.length) + CATEGORICAL_RGB.length) % CATEGORICAL_RGB.length;
  return CATEGORICAL_RGB[safe];
}

export const WAVE_DEPTH_COLORS = [
  "#2563EB",
  "#0EA5E9",
  "#14B8A6",
  "#16A34A",
  "#D97706",
  "#EA580C",
  "#DC2626",
];

export function colorForWaveDepth(depth: number): string {
  return WAVE_DEPTH_COLORS[Math.max(0, Math.min(depth, WAVE_DEPTH_COLORS.length - 1))];
}
