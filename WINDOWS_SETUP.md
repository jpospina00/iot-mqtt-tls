# Configuración en Windows

Esta guía te ayuda a configurar y compilar el proyecto en Windows.

## Requisitos Previos

1. **Python 3.7 o superior**
   - Descarga desde: https://www.python.org/downloads/
   - **IMPORTANTE**: Durante la instalación, marca la opción "Add Python to PATH"

2. **PlatformIO**
   - Instala PlatformIO Core:
     ```powershell
     pip install platformio
     ```
   - O instala PlatformIO IDE (VS Code extension)

3. **Git** (opcional, para clonar el repositorio)
   - Descarga desde: https://git-scm.com/download/win

## Configuración del Proyecto

### 1. Crear archivo .env

Crea un archivo llamado `.env` en la raíz del proyecto (al mismo nivel que `platformio.ini`).

**Ejemplo de archivo `.env`:**

```env
# Configuración de ubicación
COUNTRY=colombia
STATE=valle
CITY=tulua

# Configuración MQTT
MQTT_SERVER=mqtt.tu-dominio.com
MQTT_PORT=8883
MQTT_USER=tu_usuario
MQTT_PASSWORD=tu_contraseña

# Configuración WiFi
WIFI_SSID=tu_red
WIFI_PASSWORD=tu_contraseña_wifi

# Certificado CA — en UNA sola línea, con \n donde iría cada salto
ROOT_CA="-----BEGIN CERTIFICATE-----\nMIIFazCCA1Og...\n-----END CERTIFICATE-----"
```

El certificado tiene que ir en una sola línea: un archivo `.env` se lee línea por
línea, de modo que un valor repartido en varias se corta en la primera. El
`.env.template` del repositorio ya trae el de Let's Encrypt escrito así, listo
para copiar.

El archivo se puede guardar como lo guarde cualquier editor de Windows: la
compilación quita sola la marca de orden de bytes (BOM) y los retornos de carro
de los finales de línea `CRLF`. Esos dos detalles eran los que hacían que el
nombre de la red no coincidiera con ninguna.

### 2. Verificar que PlatformIO está instalado

Abre PowerShell o CMD y ejecuta:

```powershell
pio --version
```

Si no funciona, prueba:

```powershell
platformio --version
```

Si ninguno funciona, necesitas agregar PlatformIO al PATH o reinstalarlo.

## Compilar el Proyecto

Cualquiera de estas dos formas sirve, y las dos leen el `.env`:

### Desde PowerShell o CMD

```powershell
# Compilar
pio run -e esp32dev

# Compilar y subir
pio run -e esp32dev -t upload
```

### Desde VS Code con la extensión de PlatformIO

1. Abre VS Code
2. Abre la carpeta del proyecto
3. Haz clic en el ícono de PlatformIO en la barra lateral
4. Selecciona **Build** o **Upload**

No hay ningún paso previo. El `.env` lo lee `scripts/add_env_defines.py`, que
`platformio.ini` ejecuta antes de cada compilación.

## Solución de Problemas Comunes en Windows

### Error: "No se encontró el comando 'pio'"

**Solución:**
1. Verifica que PlatformIO está instalado:
   ```powershell
   pip show platformio
   ```

2. Si está instalado pero no funciona, agrega Python al PATH:
   - Abre "Variables de entorno" en Windows
   - Edita la variable PATH
   - Agrega: `C:\Users\TuUsuario\AppData\Local\Programs\Python\Python3x\Scripts`
   - Reinicia PowerShell/CMD

3. Reinstala PlatformIO:
   ```powershell
   pip install --upgrade platformio
   ```

### Error: "encoding" o problemas con caracteres especiales

**Solución:**
1. Abre el archivo `.env` en un editor que soporte UTF-8
2. Guarda el archivo con codificación UTF-8 (sin BOM)
3. En VS Code: Click derecho en el archivo → "Save with Encoding" → "UTF-8"

### Error: "No such file or directory: '.env'"

**Solución:**
1. Verifica que el archivo `.env` está en la raíz del proyecto (mismo nivel que `platformio.ini`)
2. Verifica que no tiene extensión oculta (no debe ser `.env.txt`)
3. En Windows Explorer, ve a "Vista" → marca "Extensiones de nombre de archivo" para ver la extensión real

### Error: Rutas con backslashes

Los scripts ahora manejan esto automáticamente, pero si ves errores:

1. Usa PowerShell en lugar de CMD (mejor manejo de rutas)
2. Ejecuta desde la raíz del proyecto:
   ```powershell
   cd C:\ruta\a\tu\proyecto
   pio run -e esp32dev
   ```

### Error: "Permission denied" o problemas de permisos

**Solución:**
1. Ejecuta PowerShell como Administrador (click derecho → "Ejecutar como administrador")
2. O verifica que tienes permisos de escritura en la carpeta del proyecto

### La compilación se detiene diciendo que falta configuración

El mensaje nombra las variables que faltan. Las causas habituales:

1. El archivo se llama `.env.txt` y no `.env`. En el Explorador, ve a **Vista** y
   marca **Extensiones de nombre de archivo** para ver el nombre real.
2. El archivo no está en la raíz del proyecto, al lado de `platformio.ini`.
3. Alguna línea no tiene la forma `CLAVE=valor`, o hay espacios alrededor del `=`.
4. Si el valor lleva espacios, va entre comillas: `WIFI_SSID="Mi Red WiFi"`

## Verificación Rápida

Para verificar que todo está configurado correctamente:

```powershell
# 1. Verificar Python
python --version

# 2. Verificar PlatformIO
pio --version

# 3. Verificar que el archivo .env existe
dir .env

# 4. Compilar (debería mostrar de dónde sale cada valor)
pio run -e esp32dev
```

Deberías ver algo como:
```
[config] COUNTRY <- .env
[config] WIFI_SSID <- .env
[config] WIFI_PASSWORD <- .env
```

El valor no se imprime, solo de dónde salió: entre esas variables hay dos
contraseñas, y el registro de una compilación en la nube es público.

## Diferencias entre Windows y Mac/Linux

| Aspecto | Windows | Mac/Linux |
|---------|---------|-----------|
| Separador de rutas | `\` | `/` |
| Comando Python | `python` o `python3` | `python3` |
| Encoding por defecto | Puede variar | UTF-8 |
| Fin de línea | `\r\n` (CRLF) | `\n` (LF) |

La compilación maneja estas diferencias sola: quita la marca de orden de bytes y los retornos de carro al leer el `.env`.

## Notas Adicionales

1. **Espacios en rutas**: Si tu proyecto está en una ruta con espacios (ej: `C:\Mis Proyectos\IoT`), los scripts deberían manejarlo, pero es mejor evitar espacios en las rutas.

2. **Antivirus**: Algunos antivirus pueden bloquear PlatformIO. Agrega la carpeta del proyecto a las exclusiones si tienes problemas.

3. **Firewall**: El primer uso de PlatformIO puede requerir permisos del firewall de Windows.

4. **Variables de entorno del sistema**: También puedes configurar las variables en Windows:
   - Panel de Control → Sistema → Variables de entorno
   - Agrega variables como `MQTT_USER`, `WIFI_SSID`, etc.
   - Estas tienen prioridad sobre el archivo `.env`

## Soporte

Si sigues teniendo problemas:

1. Verifica que estás usando la versión más reciente de los scripts
2. Revisa los logs de error completos
3. Verifica que el archivo `.env` está bien formateado
4. Prueba ejecutar PlatformIO directamente sin el script para aislar el problema
