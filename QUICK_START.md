# Inicio Rápido - Compilar y Subir Firmware

## Configuración Inicial

1. Crea un archivo `.env` en la raíz del proyecto con tus variables:
```env
COUNTRY=colombia
STATE=valle
CITY=tulua
MQTT_SERVER=mqtt.tu-servidor.com
MQTT_PORT=8883
MQTT_USER=tu_usuario
MQTT_PASSWORD=tu_contraseña
WIFI_SSID=tu_red
WIFI_PASSWORD=tu_password
```

## Compilar y subir

```bash
pio run -t upload
```

## Solo compilar, sin subir

```bash
pio run
```

Sirve igual el botón **Build** o **Upload** de la extensión de PlatformIO en VS Code.

## Notas

- El `.env` se lee solo en cada compilación, desde `scripts/add_env_defines.py`. No hay que exportar nada ni ejecutar ningún guion aparte, y funciona igual en Windows, macOS y Linux, desde la terminal o desde VS Code.
- Si falta alguna variable, la compilación se detiene **antes de compilar** y dice cuál falta. No se queda a medias con una credencial vacía.
- `ROOT_CA` es opcional: sin él se compila con el certificado de Let's Encrypt que trae `secrets.cpp`. Si se define, `scripts/add_env_defines.py` lo escribe en `include/root_ca_env.h` y el firmware usa ese. Admite varios certificados concatenados en un solo valor.
- Las variables se pasan como defines de compilación, no quedan en el código fuente
