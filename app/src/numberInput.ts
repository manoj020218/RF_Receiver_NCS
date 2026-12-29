/** Checks what is typed in a number field: the number, or why it can't be used. */
export function checkNumber(text: string, min: number, max: number): { value: number } | { error: string } {
  const value = Number(text);
  if (text.trim() === "" || !Number.isFinite(value) || value < min || value > max) return { error: `Enter ${min} to ${max}` };
  return { value };
}
