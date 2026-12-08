## Configuración de Secrets y .env (Build local y OTA)

Este proyecto usa un archivo `.env` local y GitHub Secrets para manejar credenciales de forma segura. El código no contiene secretos reales.

### Variables soportadas
- `COUNTRY`, `STATE`, `CITY`: etiquetas para formar tópicos MQTT.
- `MQTT_SERVER`, `MQTT_PORT`, `MQTT_USER` (opcional), `MQTT_PASSWORD` (opcional)
- `WIFI_SSID`, `WIFI_PASSWORD` (**opcionales y normalmente vacías**; la red de cada dispositivo entra por el portal cautivo y vive en su NVS. Ver [WIFI_SETUP.md](WIFI_SETUP.md))
- `ROOT_CA`: certificado raíz PEM en una sola línea con `\n` entre líneas. Se pueden concatenar varios en un mismo valor, uno detrás de otro, cuando el dispositivo tiene que confiar en más de una autoridad.

### Crear y llenar `.env`
1) En la raíz del proyecto, crea `.env` y agrega:

```ini
COUNTRY=colombia
STATE=valle
CITY=tulua
MQTT_SERVER=mqtt.tu-dominio.com
MQTT_PORT=8883
MQTT_USER=miuser
MQTT_PASSWORD=supersecreto
ROOT_CA=-----BEGIN CERTIFICATE-----\nMIIF...\n-----END CERTIFICATE-----
```

Notas:
- `ROOT_CA` debe quedar en una sola línea con `\n` donde corresponda salto de línea. Si no lo agregas se toma el certificado de Let's Encrypt que trae `src/secrets.cpp`, que es el que firma los certificados del broker del curso. Para comprobar cuál quedó dentro, la compilación lo dice: `[add_env_defines] ROOT_CA tomado del entorno` o `ROOT_CA sin definir`.
- `WIFI_SSID`/`WIFI_PASSWORD` se dejan fuera a propósito. Cada dispositivo queda instalado en
  un sitio distinto, con una red distinta: en el primer arranque, si la NVS está vacía, el
  firmware levanta un punto de acceso, el instalador escribe ahí el nombre y la clave de esa red,
  y quedan guardadas en la NVS. Una actualización remota no las toca. Llenarlas solo tiene
  sentido en la placa del banco de pruebas, que siempre está en la misma red; van las dos o
  ninguna, y la compilación lo dice: `red de reserva compilada en el binario` o `sin red de
  reserva`.

### Cómo compilar y subir localmente
- Compilar:
```bash
pio run
```
- Subir al dispositivo:
```bash
pio run -t upload
```

El archivo `platformio.ini` ejecuta `scripts/add_env_defines.py` como `extra_scripts`, de modo que el `.env` se lee **antes de cada compilación**, sin que haya que exportar nada ni ejecutar ningún guion aparte. Una variable de entorno del mismo nombre manda sobre lo que diga el archivo, que es como las pasa el flujo de trabajo.

Si falta alguna variable obligatoria, la compilación se detiene antes de empezar y dice cuál falta.

### Configurar GitHub Secrets (para CI/CD y OTA)
Ve a GitHub → repo → Settings → Secrets and variables → Actions → New repository secret y añade:

Secrets para build (si tu workflow los usa):
- `MQTT_SERVER`, `MQTT_USER`, `MQTT_PASSWORD`
- `ROOT_CA` (opcional; solo si el broker lo firma una autoridad distinta de Let's Encrypt)

**`WIFI_SSID` y `WIFI_PASSWORD` no van aquí.** Un secret de repositorio es un valor único para
todas las compilaciones, y la red es justo lo que cambia de un dispositivo a otro. Además las
credenciales se compilan como cadenas: el binario publicado las llevaría en claro, de modo que
cualquiera que descargue un firmware —o vuelque la memoria de una placa— se lleva la clave de esa
red. La red de cada dispositivo entra por su portal cautivo.

Secrets para OTA (usados por el trabajo `build-and-publish` de `.github/workflows/ci.yml`):
- `AWS_ACCESS_KEY_ID`, `AWS_SECRET_ACCESS_KEY`, `AWS_REGION`, `S3_BUCKET_NAME`
- `FIRMWARE_SIGNING_KEY`
- `OTA_MQTT_USER`, `OTA_MQTT_PASSWORD` (el perfil de servicio del broker, no el del sensor)

### Variables del repositorio, que no son lo mismo

En la misma pantalla, la pestaña **Variables** guarda valores a la vista. Ahí van los cuatro que
no son secretos:

| Variable | Valor típico |
|---|---|
| `COUNTRY`, `STATE`, `CITY` | los tres primeros niveles del canal de telemetría |
| `MQTT_PORT` | `8883` |
| `OTA_TANDA` | la tanda con la que arranca un despliegue |
| `OTA_PUBLIC_KEY` | la clave con la que el dispositivo comprueba firmas |

No es una cuestión de orden. **GitHub tapa el valor de un secret en todo el registro, por corto
que sea.** Con `COUNTRY` guardado como secret y valiendo `co`, en el registro se lee `[***nfig]`
donde decía `[config]`, `github.***m` donde decía `github.com` y `--***ntent-type` donde decía
`--content-type`. En una sola ejecución se contaron 266 sustituciones, y entre ellas los mensajes
de error, que son justo los que hay que poder leer.

Los flujos de trabajo aceptan las dos formas —`${{ vars.X || secrets.X }}`—, de modo que un
repositorio que ya los tenga como secrets sigue funcionando.

Si vienes de tenerlos como secrets, el paso son **dos movimientos, y el segundo es el que se
olvida**:

1. Crear la variable en la pestaña *Variables*.
2. **Borrar el secret del mismo nombre.**

Sin el segundo, el registro sigue mutilado. GitHub registra la máscara de **todo secret que el
flujo menciona**, aunque gane la variable y el valor del secret no se use: basta con que
`secrets.COUNTRY` aparezca en la expresión. Con la variable puesta y el secret todavía ahí se
contaron 214 sustituciones; una vez borrado, ninguna.

El cifrado del aviso OTA se deduce del puerto: con `MQTT_PORT` igual a `8883` se publica sobre TLS. Mientras `S3_BUCKET_NAME` esté vacío, los dos pasos de publicación se omiten.

El workflow compila, sube `firmware_*.bin` a S3 y publica un mensaje MQTT al tópico `OTA_TOPIC` definido en `src/libota.h` (por defecto `flota/esp32-s3/ota`).

### Buenas prácticas de seguridad
- No commitees `.env` (está en `.gitignore`).
- Usa credenciales por entorno (dev/stg/prod) con repos/branches separados o distintos secrets.
- Habilita Flash Encryption y Secure Boot en producción en los dispositivos.

### Referencias
- `src/secrets.cpp`: defaults vacíos; los valores vienen de `.env` o de provisioning.
- `scripts/add_env_defines.py`: extra script que inyecta `CPPDEFINES` desde `.env`/entorno.
- `.github/workflows/ota-update.yml`: workflow de compilación y OTA por MQTT.