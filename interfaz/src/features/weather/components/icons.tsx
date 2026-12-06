import type { SVGProps } from "react";

type IconoProps = SVGProps<SVGSVGElement>;

const base = { viewBox: "0 0 24 24" } as const;

export function IconoTemperatura(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M12 4.5a2.5 2.5 0 0 0-2.5 2.5v6.32a4.5 4.5 0 1 0 5 0V7A2.5 2.5 0 0 0 12 4.5Z"
				fill="currentColor"
				fillOpacity="0.22"
				stroke="currentColor"
				strokeWidth="1.6"
			/>
			<circle cx="12" cy="17" r="2.5" fill="currentColor" />
			<path
				d="M12 7.5v7"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoPresion(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<circle
				cx="12"
				cy="12"
				r="8.2"
				fill="currentColor"
				fillOpacity="0.14"
				stroke="currentColor"
				strokeWidth="1.6"
			/>
			<path
				d="M12 12 15.4 8.8"
				stroke="currentColor"
				strokeWidth="1.9"
				strokeLinecap="round"
			/>
			<circle cx="12" cy="12" r="1.5" fill="currentColor" />
			<path
				d="M6.2 15.4h2M15.8 15.4h2M12 4.6v1.6"
				stroke="currentColor"
				strokeWidth="1.4"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoHumedad(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M12 3.4c3.1 3.9 5.4 6.7 5.4 9.5A5.4 5.4 0 0 1 12 18.3a5.4 5.4 0 0 1-5.4-5.4c0-2.8 2.3-5.6 5.4-9.5Z"
				fill="currentColor"
				fillOpacity="0.28"
				stroke="currentColor"
				strokeWidth="1.6"
				strokeLinejoin="round"
			/>
			<path
				d="M10.2 13.4a2 2 0 0 0 2 2"
				stroke="currentColor"
				strokeWidth="1.5"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoSuelo(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M19.5 5.2c-6.6.2-11.4 3-13.6 7.4-1 2 0 4.3 2.2 4.6 5.2.8 9.6-3.4 11.4-12Z"
				fill="currentColor"
				fillOpacity="0.3"
				stroke="currentColor"
				strokeWidth="1.5"
				strokeLinejoin="round"
			/>
			<path
				d="M7 18.8c1.6-3.4 4.3-6.2 8-8.4"
				stroke="currentColor"
				strokeWidth="1.5"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoViento(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M3.5 8.5h9.2a2.4 2.4 0 1 0-2.4-2.4"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
			<path
				d="M3.5 12.6h13a2.5 2.5 0 1 1-2.5 2.5"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
			<path
				d="M3.5 16.8h5.7"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoRadiacion(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<circle cx="12" cy="11" r="4.1" fill="currentColor" fillOpacity="0.75" />
			<path
				d="M12 2.6v2M12 17.4v1.4M20.4 11h-2M5.6 11h-2M17.9 5.1l-1.4 1.4M7.5 15.5l-1.4 1.4M17.9 16.9l-1.4-1.4M7.5 6.5 6.1 5.1"
				stroke="currentColor"
				strokeWidth="1.7"
				strokeLinecap="round"
			/>
			<path
				d="M4 20.6h16"
				stroke="currentColor"
				strokeWidth="1.5"
				strokeLinecap="round"
				strokeOpacity="0.5"
			/>
		</svg>
	);
}

export function IconoSol(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<circle cx="12" cy="12" r="5.2" fill="currentColor" fillOpacity="0.85" />
			<path
				d="M12 1.8v2.2M12 20v2.2M22.2 12H20M4 12H1.8M19.2 4.8l-1.6 1.6M6.4 17.6l-1.6 1.6M19.2 19.2l-1.6-1.6M6.4 6.4 4.8 4.8"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoNubeSol(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<circle
				cx="16.5"
				cy="7.5"
				r="3.4"
				fill="currentColor"
				fillOpacity="0.8"
			/>
			<path
				d="M16.5 1.4v1.3M22.6 7.5h-1.3M20.8 3.2l-.9.9M20.8 11.8l-.9-.9"
				stroke="currentColor"
				strokeWidth="1.5"
				strokeLinecap="round"
			/>
			<path
				d="M7.4 20.5a4.1 4.1 0 0 1-.5-8.2 5.6 5.6 0 0 1 10.7 1.4 3.4 3.4 0 0 1-.6 6.8H7.4Z"
				fill="currentColor"
				fillOpacity="0.32"
				stroke="currentColor"
				strokeWidth="1.6"
				strokeLinejoin="round"
			/>
		</svg>
	);
}

export function IconoNube(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M6.9 19.8a4.4 4.4 0 0 1-.6-8.7 5.9 5.9 0 0 1 11.3 1.5 3.6 3.6 0 0 1-.7 7.2H6.9Z"
				fill="currentColor"
				fillOpacity="0.42"
				stroke="currentColor"
				strokeWidth="1.6"
				strokeLinejoin="round"
			/>
		</svg>
	);
}

export function IconoLuna(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M20.2 14.6A8.4 8.4 0 0 1 9.4 3.8 8.8 8.8 0 1 0 20.2 14.6Z"
				fill="currentColor"
				fillOpacity="0.55"
				stroke="currentColor"
				strokeWidth="1.6"
				strokeLinejoin="round"
			/>
		</svg>
	);
}

export function IconoWifi(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M3.6 9.2a13 13 0 0 1 16.8 0M6.7 12.7a8.4 8.4 0 0 1 10.6 0M9.6 16.1a4 4 0 0 1 4.8 0"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
			<circle cx="12" cy="19.4" r="1.6" fill="currentColor" />
		</svg>
	);
}

export function IconoReloj(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<circle
				cx="12"
				cy="12"
				r="8.6"
				fill="currentColor"
				fillOpacity="0.12"
				stroke="currentColor"
				strokeWidth="1.6"
			/>
			<path
				d="M12 7.2V12l3.3 2"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoEstacion(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<path
				d="M9 21V8.5"
				stroke="currentColor"
				strokeWidth="1.8"
				strokeLinecap="round"
			/>
			<circle
				cx="9"
				cy="4.6"
				r="2.1"
				fill="currentColor"
				fillOpacity="0.6"
				stroke="currentColor"
				strokeWidth="1.5"
			/>
			<path
				d="M6.4 21h5.2M14.2 12.4h4.6M16.5 12.4V21"
				stroke="currentColor"
				strokeWidth="1.6"
				strokeLinecap="round"
			/>
		</svg>
	);
}

export function IconoSenal(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<rect
				x="3.2"
				y="14.4"
				width="3.4"
				height="6.2"
				rx="1.2"
				fill="currentColor"
				fillOpacity="0.45"
			/>
			<rect
				x="8.4"
				y="10.8"
				width="3.4"
				height="9.8"
				rx="1.2"
				fill="currentColor"
				fillOpacity="0.65"
			/>
			<rect
				x="13.6"
				y="7.2"
				width="3.4"
				height="13.4"
				rx="1.2"
				fill="currentColor"
				fillOpacity="0.85"
			/>
			<rect
				x="18.8"
				y="3.6"
				width="3.4"
				height="17"
				rx="1.2"
				fill="currentColor"
				fillOpacity="0.3"
			/>
		</svg>
	);
}

export function IconoChip(props: IconoProps) {
	return (
		<svg aria-hidden="true" focusable="false" {...base} fill="none" {...props}>
			<rect
				x="6.4"
				y="6.4"
				width="11.2"
				height="11.2"
				rx="2.4"
				fill="currentColor"
				fillOpacity="0.2"
				stroke="currentColor"
				strokeWidth="1.5"
			/>
			<rect x="10" y="10" width="4" height="4" rx="1.2" fill="currentColor" />
			<path
				d="M9.6 3.4v3M14.4 3.4v3M9.6 17.6v3M14.4 17.6v3M3.4 9.6h3M3.4 14.4h3M17.6 9.6h3M17.6 14.4h3"
				stroke="currentColor"
				strokeWidth="1.4"
				strokeLinecap="round"
			/>
		</svg>
	);
}
