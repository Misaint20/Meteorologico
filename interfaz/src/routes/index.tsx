import { createFileRoute } from "@tanstack/react-router";
import { PanelEstacion } from "#/features/weather";

export const Route = createFileRoute("/")({
	head: () => ({
		meta: [
			{ title: "Estación Meteorológica · ESP32" },
			{
				name: "description",
				content:
					"Panel en vivo de la estación meteorológica ESP32: temperatura, presión, humedad, suelo, radiación y viento.",
			},
			{ name: "theme-color", content: "#050d1c" },
		],
	}),
	component: PanelEstacion,
});
