import type { Lectura } from "./schema";

/* Cinco muestras perdidas a 2 s: el enlace sigue abierto pero ya no publica. */
export const UMBRAL_OBSOLETO_MS = 10_000;

export function esObsoleta(lectura: Lectura | null, ahora: number): boolean {
	if (!lectura) return false;
	return ahora - lectura.recibidoEn > UMBRAL_OBSOLETO_MS;
}
