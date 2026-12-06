import { MAX_HISTORIAL } from "./historial";
import type { Lectura } from "./schema";

const NOMBRE = "meteo";
const VERSION = 1;
const ALMACEN = "lecturas";

interface Registro extends Lectura {
	clave: string;
}

let promesaDb: Promise<IDBDatabase> | null = null;

/** Identidad estable de la muestra, también entre recargas. */
function claveDe(lectura: Lectura): string {
	return `${lectura.estacion}:${lectura.seq}:${lectura.uptime}`;
}

function abrir(): Promise<IDBDatabase> {
	if (!promesaDb) {
		promesaDb = new Promise<IDBDatabase>((resolver, rechazar) => {
			const solicitud = indexedDB.open(NOMBRE, VERSION);

			solicitud.onupgradeneeded = () => {
				const db = solicitud.result;
				if (db.objectStoreNames.contains(ALMACEN)) return;
				const almacen = db.createObjectStore(ALMACEN, { keyPath: "clave" });
				almacen.createIndex("momento", "recibidoEn");
			};

			solicitud.onsuccess = () => resolver(solicitud.result);
			solicitud.onerror = () => rechazar(solicitud.error);
		}).catch((error) => {
			promesaDb = null;
			throw error;
		});
	}

	return promesaDb;
}

function aLectura(fila: Registro): Lectura {
	const { clave: _clave, ...lectura } = fila;
	return lectura;
}

/** Últimas muestras guardadas, de la más antigua a la más reciente. */
export async function cargarHistorial(): Promise<Lectura[]> {
	if (typeof indexedDB === "undefined") return [];

	try {
		const db = await abrir();
		return await new Promise<Lectura[]>((resolver) => {
			const solicitud = db
				.transaction(ALMACEN, "readonly")
				.objectStore(ALMACEN)
				.getAll();

			solicitud.onsuccess = () => {
				const filas = (solicitud.result as Registro[])
					.map(aLectura)
					.sort((a, b) => a.recibidoEn - b.recibidoEn)
					.slice(-MAX_HISTORIAL);
				resolver(filas);
			};
			solicitud.onerror = () => resolver([]);
		});
	} catch {
		// Sin IndexedDB (modo privado) la app sigue funcionando solo en memoria.
		return [];
	}
}

/** Inserta o actualiza las muestras y elimina las más viejas. */
export async function guardarLecturas(lecturas: Lectura[]): Promise<void> {
	if (lecturas.length === 0 || typeof indexedDB === "undefined") return;

	try {
		const db = await abrir();

		await new Promise<void>((resolver) => {
			const tx = db.transaction(ALMACEN, "readwrite");
			const almacen = tx.objectStore(ALMACEN);
			for (const lectura of lecturas)
				almacen.put({ ...lectura, clave: claveDe(lectura) });
			tx.oncomplete = () => resolver();
			tx.onerror = () => resolver();
			tx.onabort = () => resolver();
		});

		await podar(db);
	} catch {
		// Cuota llena o almacenamiento bloqueado: se conserva solo el historial vivo.
	}
}

async function podar(db: IDBDatabase): Promise<void> {
	await new Promise<void>((resolver) => {
		const tx = db.transaction(ALMACEN, "readwrite");
		const almacen = tx.objectStore(ALMACEN);
		const cuenta = almacen.count();

		cuenta.onsuccess = () => {
			const sobrantes = cuenta.result - MAX_HISTORIAL;
			if (sobrantes <= 0) return;

			let borrados = 0;
			const cursor = almacen.index("momento").openCursor();
			cursor.onsuccess = () => {
				const actual = cursor.result;
				if (!actual || borrados >= sobrantes) return;
				actual.delete();
				borrados += 1;
				actual.continue();
			};
		};

		tx.oncomplete = () => resolver();
		tx.onerror = () => resolver();
		tx.onabort = () => resolver();
	});
}
