import { useEffect, useState } from "react";

/** Reloj compartido de un segundo para recalcular la antigüedad de la lectura. */
export function useAhora(intervaloMs = 1000): number {
	const [ahora, setAhora] = useState(() => Date.now());

	useEffect(() => {
		const temporizador = setInterval(() => setAhora(Date.now()), intervaloMs);
		return () => clearInterval(temporizador);
	}, [intervaloMs]);

	return ahora;
}
