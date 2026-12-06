import { createFileRoute } from "@tanstack/react-router";
import { json } from "@tanstack/react-start";
import { obtenerInstantanea, registrarPayload } from "#/server/weather-store";

export const Route = createFileRoute("/api/weather")({
	server: {
		handlers: {
			GET: () => json(obtenerInstantanea()),

			POST: async ({ request }) => {
				const clave = process.env.ESTACION_API_KEY;
				if (clave && request.headers.get("x-station-key") !== clave) {
					return json({ error: "clave de estación inválida" }, { status: 401 });
				}

				const cuerpo = await request.json().catch(() => null);
				const lectura = registrarPayload(cuerpo, "esp32");

				if (!lectura)
					return json({ error: "lectura inválida" }, { status: 400 });
				return json({ ok: true, seq: lectura.seq });
			},
		},
	},
});
