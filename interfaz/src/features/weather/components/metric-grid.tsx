import { numero, sensacionTermica } from "../format";
import type { Lectura } from "../schema";
import {
	IconoHumedad,
	IconoPresion,
	IconoSuelo,
	IconoTemperatura,
} from "./icons";
import { TarjetaMetrica } from "./metric-card";

interface Props {
	lectura: Lectura | null;
	className?: string;
}

export function RejillaMetricas({ lectura, className }: Props) {
	const sensacion = sensacionTermica(
		lectura?.temp ?? null,
		lectura?.humedad ?? null,
	);

	return (
		<div
			className={`grid grid-cols-2 gap-3 sm:gap-4 lg:grid-cols-4 ${className ?? ""}`}
		>
			<TarjetaMetrica
				etiqueta="Temperatura"
				valor={numero(lectura?.temp, 1)}
				unidad="°C"
				detalle={
					sensacion != null
						? `Sensación ${numero(sensacion, 1)} °C`
						: "BMP280 / DHT11"
				}
				icono={<IconoTemperatura className="size-5 text-rose-300" />}
				acento="text-rose-300"
				barra="bg-rose-300/80"
				progreso={lectura?.temp != null ? (lectura.temp + 10) / 60 : undefined}
			/>

			<TarjetaMetrica
				etiqueta="Presión"
				valor={numero(lectura?.presion, 1)}
				unidad="hPa"
				detalle={
					lectura?.presion
						? lectura.presion >= 1013
							? "Por encima de la norma"
							: "Por debajo de la norma"
						: "BMP280"
				}
				icono={<IconoPresion className="size-5 text-indigo-300" />}
				acento="text-indigo-300"
				barra="bg-indigo-300/80"
				progreso={
					lectura?.presion != null ? (lectura.presion - 950) / 100 : undefined
				}
			/>

			<TarjetaMetrica
				etiqueta="Humedad aire"
				valor={numero(lectura?.humedad, 0)}
				unidad="%"
				detalle={
					lectura?.humedad != null ? categoriaHumedad(lectura.humedad) : "DHT11"
				}
				icono={<IconoHumedad className="size-5 text-sky-300" />}
				acento="text-sky-300"
				barra="bg-sky-300/80"
				progreso={lectura?.humedad != null ? lectura.humedad / 100 : undefined}
			/>

			<TarjetaMetrica
				etiqueta="Humedad suelo"
				valor={numero(lectura?.suelo, 0)}
				unidad="%"
				detalle={
					lectura?.suelo != null ? categoriaSuelo(lectura.suelo) : "ADC1_CH6"
				}
				icono={<IconoSuelo className="size-5 text-emerald-300" />}
				acento="text-emerald-300"
				barra="bg-emerald-300/80"
				progreso={lectura?.suelo != null ? lectura.suelo / 100 : undefined}
			/>
		</div>
	);
}

function categoriaHumedad(valor: number) {
	if (valor < 35) return "Ambiente seco";
	if (valor < 65) return "Ambiente confortable";
	return "Ambiente húmedo";
}

function categoriaSuelo(valor: number) {
	if (valor < 25) return "Sustrato seco · riego necesario";
	if (valor < 55) return "Humedad adecuada";
	return "Sustrato saturado";
}
