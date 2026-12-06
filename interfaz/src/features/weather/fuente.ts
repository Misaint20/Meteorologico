import { useCallback, useEffect, useState } from "react";

export type ModoFuente = "servidor" | "directo";

export interface ConfigFuente {
	modo: ModoFuente;
	ip: string;
}

/** Por defecto se lee el ESP32 en su punto de acceso, sin datos de relleno. */
export const FUENTE_INICIAL: ConfigFuente = {
	modo: "directo",
	ip: "192.168.4.1",
};

const CLAVE = "meteo.fuente";

export function urlBaseDirecta(ip: string): string {
	const limpia = ip
		.trim()
		.replace(/^https?:\/\//i, "")
		.replace(/\/+$/, "");
	return `http://${limpia}`;
}

function esConfigValida(valor: unknown): valor is ConfigFuente {
	if (typeof valor !== "object" || valor === null) return false;
	const posible = valor as Partial<ConfigFuente>;
	return (
		(posible.modo === "servidor" || posible.modo === "directo") &&
		typeof posible.ip === "string"
	);
}

export function useFuenteDatos() {
	const [fuente, setFuente] = useState<ConfigFuente>(FUENTE_INICIAL);

	useEffect(() => {
		const crudo = window.localStorage.getItem(CLAVE);
		if (!crudo) return;
		try {
			const guardado: unknown = JSON.parse(crudo);
			if (esConfigValida(guardado)) setFuente(guardado);
		} catch {
			// ajuste corrupto: se descarta y queda el valor inicial
		}
	}, []);

	const actualizar = useCallback((siguiente: ConfigFuente) => {
		setFuente(siguiente);
		window.localStorage.setItem(CLAVE, JSON.stringify(siguiente));
	}, []);

	return { fuente, actualizar };
}
