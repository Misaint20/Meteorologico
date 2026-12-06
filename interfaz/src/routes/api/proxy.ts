import { createFileRoute } from "@tanstack/react-router";
import { json } from "@tanstack/react-start";
import {
	ipPrivadaValida,
	leerEstacion,
	RUTAS_PERMITIDAS,
} from "#/server/estacion-remota";

const CABECERAS = {
	"Content-Type": "application/json; charset=utf-8",
	"Cache-Control": "no-store",
};

/**
 * Lee el ESP32 desde el servidor. Permite el modo directo aunque la web se
 * sirva por HTTPS (contenido mixto) o el navegador esté en otra red.
 */
export const Route = createFileRoute("/api/proxy")({
	server: {
		handlers: {
			GET: async ({ request }) => {
				const parametros = new URL(request.url).searchParams;
				const ip = (parametros.get("ip") ?? "").trim();
				const ruta = parametros.get("ruta") ?? "/api/weather";

				if (!ipPrivadaValida(ip))
					return json(
						{ error: "IP inválida: se espera una dirección privada de la LAN" },
						{ status: 400, headers: CABECERAS },
					);

				if (!RUTAS_PERMITIDAS.has(ruta))
					return json(
						{ error: `ruta no permitida: ${ruta}` },
						{ status: 400, headers: CABECERAS },
					);

				try {
					const respuesta = await leerEstacion(ip, ruta);
					return new Response(respuesta.cuerpo, {
						status: respuesta.estado,
						headers: CABECERAS,
					});
				} catch {
					return json(
						{ error: `no se pudo alcanzar el ESP32 en ${ip}` },
						{ status: 502, headers: CABECERAS },
					);
				}
			},
		},
	},
});
