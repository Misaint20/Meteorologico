import { z } from "zod";

const numero = (min: number, max: number) =>
	z.number().finite().min(min).max(max).nullable().optional();

/** Formato que publica el ESP32 en cada muestra. */
export const payloadSchema = z.object({
	estacion: z.string().trim().min(1).max(40).optional(),
	seq: z.number().int().nonnegative().optional(),
	uptime: z.number().nonnegative().optional(),
	sensores: z.number().int().nonnegative().optional(),
	temp: numero(-90, 90),
	presion: numero(300, 1200),
	humedad: numero(0, 100),
	lux: numero(0, 200_000),
	radiacion: numero(0, 3000),
	suelo: numero(0, 100),
	viento: numero(0, 150),
	racha: numero(0, 150),
	rssi: z.number().int().min(-120).max(0).nullable().optional(),
});

export type PayloadEstacion = z.infer<typeof payloadSchema>;

export type Origen = "esp32";

export interface Lectura {
	estacion: string;
	seq: number;
	uptime: number;
	sensores: number;
	temp: number | null;
	presion: number | null;
	humedad: number | null;
	lux: number | null;
	radiacion: number | null;
	suelo: number | null;
	viento: number | null;
	racha: number | null;
	rssi: number | null;
	recibidoEn: number;
	origen: Origen;
}

export function normalizarLectura(
	datos: PayloadEstacion,
	origen: Origen,
): Lectura {
	return {
		estacion: datos.estacion ?? "estacion-01",
		seq: datos.seq ?? 0,
		uptime: datos.uptime ?? 0,
		sensores: datos.sensores ?? 0,
		temp: datos.temp ?? null,
		presion: datos.presion ?? null,
		humedad: datos.humedad ?? null,
		lux: datos.lux ?? null,
		radiacion: datos.radiacion ?? null,
		suelo: datos.suelo ?? null,
		viento: datos.viento ?? null,
		racha: datos.racha ?? null,
		rssi: datos.rssi ?? null,
		recibidoEn: Date.now(),
		origen,
	};
}

export interface Instantanea {
	ultima: Lectura | null;
	historial: Lectura[];
}

export type EventoFlujo =
	| { tipo: "instantanea"; datos: Instantanea }
	| { tipo: "lectura"; datos: Lectura };
