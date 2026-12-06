import type { Lectura } from "./schema";

const formateadores = new Map<number, Intl.NumberFormat>();

function formateador(decimales: number) {
	const clave = decimales;
	const existente = formateadores.get(clave);
	if (existente) return existente;
	const nuevo = new Intl.NumberFormat("es-MX", {
		minimumFractionDigits: decimales,
		maximumFractionDigits: decimales,
	});
	formateadores.set(clave, nuevo);
	return nuevo;
}

export function numero(
	valor: number | null | undefined,
	decimales = 1,
): string {
	if (valor == null || Number.isNaN(valor)) return "—";
	return formateador(decimales).format(valor);
}

export const hora = new Intl.DateTimeFormat("es-MX", {
	hour: "2-digit",
	minute: "2-digit",
});

export function horaCorta(marca: number | null | undefined): string {
	if (!marca) return "—";
	return hora.format(new Date(marca));
}

export function haceCuanto(
	marca: number | null | undefined,
	ahora: number,
): string {
	if (!marca) return "sin datos";
	const segundos = Math.max(0, Math.round((ahora - marca) / 1000));
	if (segundos < 5) return "ahora";
	if (segundos < 60) return `hace ${segundos} s`;
	const minutos = Math.round(segundos / 60);
	return `hace ${minutos} min`;
}

export function uptimeLegible(segundos: number | null | undefined): string {
	if (!segundos) return "—";
	const s = Math.floor(segundos);
	const d = Math.floor(s / 86400);
	const h = Math.floor((s % 86400) / 3600);
	const m = Math.floor((s % 3600) / 60);
	if (d > 0) return `${d} d ${h} h`;
	if (h > 0) return `${h} h ${m} min`;
	return `${m} min`;
}

/** Índice de calor simplificado (Rothfusz); solo aplica con calor y humedad altos. */
export function sensacionTermica(
	temp: number | null,
	humedad: number | null,
): number | null {
	if (temp == null) return null;
	if (temp < 27 || humedad == null) return temp;
	const t = temp;
	const h = humedad;
	return (
		-8.784695 +
		1.61139411 * t +
		2.338549 * h -
		0.14611605 * t * h -
		0.012308094 * t * t -
		0.016424828 * h * h +
		0.002211732 * t * t * h +
		0.00072546 * t * h * h -
		0.000003582 * t * t * h * h
	);
}

export function categoriaViento(kmh: number | null): string {
	if (kmh == null) return "sin lectura";
	if (kmh < 1) return "Calma";
	if (kmh < 12) return "Brisa ligera";
	if (kmh < 20) return "Brisa suave";
	if (kmh < 39) return "Viento moderado";
	if (kmh < 62) return "Viento fuerte";
	return "Viento muy fuerte";
}

export type Condicion = "despejado" | "parcial" | "cubierto" | "nocturno";

export function condicionClima(lectura: Lectura | null): {
	clave: Condicion;
	etiqueta: string;
} {
	if (!lectura) return { clave: "parcial", etiqueta: "Esperando lectura" };

	const radiacion = lectura.radiacion;
	const lux = lectura.lux;

	if (lux != null && lux < 50)
		return { clave: "nocturno", etiqueta: "Sin luz solar" };
	if (radiacion == null) return { clave: "parcial", etiqueta: "Sin radiación" };
	if (radiacion > 520)
		return { clave: "despejado", etiqueta: "Cielo despejado" };
	if (radiacion > 220) return { clave: "parcial", etiqueta: "Nubes dispersas" };
	return { clave: "cubierto", etiqueta: "Cielo cubierto" };
}

export function extremos(
	historial: Lectura[],
	campo: "temp" | "humedad" | "viento" | "suelo",
) {
	const valores = historial
		.map((lectura) => lectura[campo])
		.filter((valor): valor is number => valor != null);

	if (valores.length === 0) return { min: null, max: null };
	return { min: Math.min(...valores), max: Math.max(...valores) };
}
