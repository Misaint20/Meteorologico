#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_wifi_types.h"

#define WIFI_MAX_REDES 14

esp_err_t wifi_conectar(void);

bool wifi_conectado(void);

int8_t wifi_rssi(void);

/* SSID de la red a la que está conectado; cadena vacía si no hay enlace. */
void wifi_ssid_actual(char *destino, size_t largo);

/* IP de la estación en la red local; cadena vacía si no hay enlace. */
void wifi_ip_actual(char *destino, size_t largo);

/* IP real del punto de acceso; cadena vacía si el AP no tiene dirección. */
void wifi_ap_ip(char *destino, size_t largo);

/* Activa o desactiva el punto de acceso sin reiniciar el equipo. */
esp_err_t wifi_aplicar_ap(bool activo);

/* Reaplica las credenciales guardadas y reconecta. */
esp_err_t wifi_reconectar(void);

/* Escaneo bloqueante (~2-4 s); devuelve cuántas redes se encontraron. */
uint16_t wifi_escanear(wifi_ap_record_t *lista, uint16_t maximo);
