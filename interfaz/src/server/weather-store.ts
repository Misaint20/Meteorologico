import type {
	EventoFlujo,
	Instantanea,
	Lectura,
	Origen,
} from "#/features/weather/schema";
import { normalizarLectura, payloadSchema } from "#/features/weather/schema";

const MAX_HISTORIAL = 90;

type Oyente = (evento: EventoFlujo) => void;

interface Estado {
	ultima: Lectura | null;
	historial: Lectura[];
	oyentes: Set<Oyente>;
	seq: number;
}

const global_store = globalThis as unknown as { __estacionMeteoReal?: Estado };

if (!global_store.__estacionMeteoReal)
	global_store.__estacionMeteoReal = {
		ultima: null,
		historial: [],
		oyentes: new Set(),
		seq: 0,
	};

const estado: Estado = global_store.__estacionMeteoReal;

function emitir(evento: EventoFlujo) {
	for (const oyente of estado.oyentes) oyente(evento);
}

function archivar(lectura: Lectura) {
	estado.ultima = lectura;
	estado.historial = [...estado.historial, lectura].slice(-MAX_HISTORIAL);
}

/** Solo contiene lo que publica el ESP32; sin muestras se queda vacío. */
export function obtenerInstantanea(): Instantanea {
	return { ultima: estado.ultima, historial: estado.historial };
}

export function suscribir(oyente: Oyente): () => void {
	estado.oyentes.add(oyente);
	return () => {
		estado.oyentes.delete(oyente);
	};
}

export function registrarPayload(
	cuerpo: unknown,
	origen: Origen,
): Lectura | null {
	const parseado = payloadSchema.safeParse(cuerpo);
	if (!parseado.success) return null;

	const lectura = normalizarLectura(parseado.data, origen);
	archivar(lectura);
	estado.seq = lectura.seq;
	emitir({ tipo: "lectura", datos: lectura });
	return lectura;
}
