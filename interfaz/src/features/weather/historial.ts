import type { Lectura } from "./schema";

export const MAX_HISTORIAL = 240;

/**
 * Dos lecturas son la misma muestra si comparten el instante en que el servidor
 * las recibió (SSE) o la identidad que publica el ESP32 (sondeo repetido).
 */
export function mismaMuestra(a: Lectura, b: Lectura): boolean {
	if (a.estacion !== b.estacion) return false;
	if (a.recibidoEn === b.recibidoEn) return true;
	return a.seq === b.seq && a.uptime === b.uptime;
}

/** Reemplaza la muestra repetida en su sitio; si es nueva, la agrega al final. */
export function agregarLectura(
	historial: Lectura[],
	lectura: Lectura,
): Lectura[] {
	const indice = historial.findIndex((item) => mismaMuestra(item, lectura));

	if (indice !== -1) {
		const copia = [...historial];
		copia[indice] = lectura;
		return copia;
	}

	return [...historial, lectura].slice(-MAX_HISTORIAL);
}

export function combinarHistorial(
	previo: Lectura[],
	nuevas: Lectura[],
): Lectura[] {
	let resultado = previo;
	for (const lectura of nuevas) resultado = agregarLectura(resultado, lectura);
	return resultado
		.sort((a, b) => a.recibidoEn - b.recibidoEn)
		.slice(-MAX_HISTORIAL);
}
