import { createFileRoute } from "@tanstack/react-router";
import { json } from "@tanstack/react-start";
import { descubrirEstaciones } from "#/server/descubrir";

export const Route = createFileRoute("/api/descubrir")({
	server: {
		handlers: {
			GET: async () => json({ dispositivos: await descubrirEstaciones() }),
		},
	},
});
