import { useEffect, useState } from "react";
import { pedirEstacion } from "./cliente-esp32";
import type { ConfigFuente } from "./fuente";
import { agregarLectura, combinarHistorial, mismaMuestra } from "./historial";
import { cargarHistorial, guardarLecturas } from "./historial-local";
import type { Instantanea, Lectura, PayloadEstacion } from "./schema";
import { normalizarLectura } from "./schema";

export interface EstadoFlujo {
	ultima: Lectura | null;
	historial: Lectura[];
	conectado: boolean;
	latencia: number | null;
}

const ESTADO_INICIAL: EstadoFlujo = {
	ultima: null,
	historial: [],
	conectado: false,
	latencia: null,
};
const INTERVALO_DIRECTO_MS = 2000;

export function useFlujoClima(fuente: ConfigFuente): EstadoFlujo {
	const [estado, setEstado] = useState<EstadoFlujo>(ESTADO_INICIAL);
	const ip = fuente.modo === "directo" ? fuente.ip : "";
	const modo = fuente.modo;

	useEffect(() => {
		let activo = true;
		setEstado(ESTADO_INICIAL);

		// Recupera lo guardado para que el gráfico sobreviva a recargas y reinicios.
		void cargarHistorial().then((guardadas) => {
			if (!activo || guardadas.length === 0) return;
			setEstado((previo) => ({
				...previo,
				historial: combinarHistorial(guardadas, previo.historial),
			}));
		});

		if (modo === "servidor") {
			const origen = new EventSource("/api/weather-stream");

			origen.addEventListener("open", () =>
				setEstado((previo) => ({ ...previo, conectado: true })),
			);
			origen.addEventListener("error", () =>
				setEstado((previo) => ({ ...previo, conectado: false })),
			);

			origen.addEventListener("instantanea", (mensaje) => {
				const datos = JSON.parse(
					(mensaje as MessageEvent<string>).data,
				) as Instantanea;
				void guardarLecturas(datos.historial);
				setEstado((previo) => ({
					ultima: datos.ultima,
					historial: combinarHistorial(previo.historial, datos.historial),
					conectado: true,
					latencia: null,
				}));
			});

			origen.addEventListener("lectura", (mensaje) => {
				const lectura = JSON.parse(
					(mensaje as MessageEvent<string>).data,
				) as Lectura;
				void guardarLecturas([lectura]);
				setEstado((previo) => ({
					ultima: lectura,
					historial: agregarLectura(previo.historial, lectura),
					conectado: true,
					latencia: previo.latencia,
				}));
			});

			return () => {
				activo = false;
				origen.close();
			};
		}

		const consultar = async () => {
			const inicio = performance.now();
			try {
				const respuesta = await pedirEstacion(ip, "/api/weather");
				if (!respuesta.ok) throw new Error(`HTTP ${respuesta.status}`);

				const datos = (await respuesta.json()) as PayloadEstacion;
				const lectura = normalizarLectura(datos, "esp32");
				if (!activo) return;

				setEstado((previo) => {
					// Si el ESP32 reenvía la misma muestra, conserva su hora original:
					// así la obsolescencia se mide por datos nuevos, no por respuestas.
					const repetida =
						previo.ultima != null && mismaMuestra(previo.ultima, lectura);
					const ajustada = repetida
						? {
								...lectura,
								recibidoEn: previo.ultima?.recibidoEn ?? lectura.recibidoEn,
							}
						: lectura;

					void guardarLecturas([ajustada]);
					return {
						ultima: ajustada,
						historial: agregarLectura(previo.historial, ajustada),
						conectado: true,
						latencia: Math.round(performance.now() - inicio),
					};
				});
			} catch {
				if (activo)
					setEstado((previo) => ({
						...previo,
						conectado: false,
						latencia: null,
					}));
			}
		};

		void consultar();
		const temporizador = setInterval(
			() => void consultar(),
			INTERVALO_DIRECTO_MS,
		);

		return () => {
			activo = false;
			clearInterval(temporizador);
		};
	}, [modo, ip]);

	return estado;
}
