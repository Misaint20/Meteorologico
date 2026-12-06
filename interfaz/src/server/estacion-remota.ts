/** Solo se aceptan direcciones de la LAN: evita que el proxy salga a internet. */
export function ipPrivadaValida(ip: string): boolean {
	const partes = ip.split(".");
	if (partes.length !== 4) return false;

	const octetos = partes.map((parte) =>
		/^\d{1,3}$/.test(parte) ? Number(parte) : Number.NaN,
	);
	if (octetos.some((valor) => !Number.isInteger(valor) || valor > 255))
		return false;

	const [a, b] = octetos;
	return (
		a === 10 || (a === 172 && b >= 16 && b <= 31) || (a === 192 && b === 168)
	);
}

/** Rutas del panel del ESP32 que el proxy puede reenviar. */
export const RUTAS_PERMITIDAS = new Set([
	"/api/weather",
	"/api/estado",
	"/api/scan",
]);

export interface RespuestaEstacion {
	estado: number;
	cuerpo: string;
}

const TIEMPO_LIMITE_MS = 5000;

/** Consulta la estación desde el servidor, que sí puede ver la LAN y no sufre contenido mixto. */
export async function leerEstacion(
	ip: string,
	ruta: string,
): Promise<RespuestaEstacion> {
	const control = new AbortController();
	const corte = setTimeout(() => control.abort(), TIEMPO_LIMITE_MS);

	try {
		const respuesta = await fetch(`http://${ip}${ruta}`, {
			cache: "no-store",
			// El panel del ESP32 no redirige; seguir una redirección solo añadiría latencia.
			redirect: "manual",
			headers: { Accept: "application/json" },
			signal: control.signal,
		});
		return { estado: respuesta.status, cuerpo: await respuesta.text() };
	} finally {
		clearTimeout(corte);
	}
}
