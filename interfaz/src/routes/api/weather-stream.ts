import { createFileRoute } from "@tanstack/react-router";
import { obtenerInstantanea, suscribir } from "#/server/weather-store";

export const Route = createFileRoute("/api/weather-stream")({
	server: {
		handlers: {
			GET: ({ request }) => {
				const codificador = new TextEncoder();

				const flujo = new ReadableStream<Uint8Array>({
					start(controlador) {
						let cerrado = false;

						const enviar = (evento: string, datos: unknown) => {
							if (cerrado) return;
							const bloque = `event: ${evento}\ndata: ${JSON.stringify(datos)}\n\n`;
							try {
								controlador.enqueue(codificador.encode(bloque));
							} catch {
								cerrado = true;
							}
						};

						enviar("instantanea", obtenerInstantanea());

						const baja = suscribir((evento) =>
							enviar(evento.tipo, evento.datos),
						);

						// Los proxies y el navegador cortan flujos inactivos sin un latido periódico.
						const latido = setInterval(() => {
							if (cerrado) return;
							try {
								controlador.enqueue(codificador.encode(": latido\n\n"));
							} catch {
								cerrado = true;
							}
						}, 15000);

						const cerrar = () => {
							if (cerrado) return;
							cerrado = true;
							clearInterval(latido);
							baja();
							try {
								controlador.close();
							} catch {
								// el cliente ya cerró el flujo
							}
						};

						request.signal.addEventListener("abort", cerrar);
					},
				});

				return new Response(flujo, {
					headers: {
						"Content-Type": "text/event-stream; charset=utf-8",
						"Cache-Control": "no-cache, no-transform",
						Connection: "keep-alive",
						"X-Accel-Buffering": "no",
					},
				});
			},
		},
	},
});
