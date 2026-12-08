# Define en tiempo de compilacion la configuracion del firmware.
#
# De donde salen los valores, por orden de prioridad:
#   1. Las variables de entorno del proceso. Es por donde las pasa el flujo de
#      trabajo, que no tiene archivo .env.
#   2. El archivo .env de la raiz del proyecto.
#
# Este guion se ejecuta como paso previo de cada compilacion (extra_scripts en
# platformio.ini), de modo que el .env se lee **siempre**: desde la terminal,
# desde el boton de compilar de VS Code, en Windows, en macOS y en Linux.
#
# Antes no era asi. platformio.ini leia la configuracion con ${sysenv.VARIABLE},
# que toma la variable del entorno del proceso y no sabe nada de ningun archivo.
# Funcionaba solo si antes se habia ejecutado "set -a && source .env && set +a",
# que es una orden de bash y no existe en PowerShell ni en CMD. En Windows las
# variables nunca llegaban, y el fallo salia como un error de C++ en secrets.cpp
# -"expected primary-expression"- que no menciona el .env por ninguna parte.
#
# Peor todavia: "-D WIFI_SSID=\"\"" deja la macro **definida y vacia**, de modo
# que el #ifndef de secrets.cpp no entra y el valor por defecto no se usa. La
# placa arrancaba, no conectaba a ninguna red y se quedaba midiendo en silencio.
# Por eso aqui una variable que falta **no se define**, y la compilacion se
# detiene diciendo cual falta.
import os
import sys
from pathlib import Path

Import("env")

# ---------------------------------------------------------------------------
# Lectura del .env
# ---------------------------------------------------------------------------

def leer_archivo_env(ruta):
    """Devuelve un diccionario con lo que haya en el archivo; vacio si no esta.

    Dos detalles que solo se notan en Windows y que aqui quedan resueltos:
    el BOM que agregan algunos editores al guardar en UTF-8, que se pegaria al
    nombre de la primera variable y la volveria irreconocible; y el retorno de
    carro de los finales de linea, que viajaria dentro del valor y haria que el
    nombre de la red no coincidiera con ninguna.
    """
    valores = {}
    if not ruta.exists():
        return valores
    with open(ruta, encoding="utf-8-sig") as f:
        for numero, linea in enumerate(f, 1):
            linea = linea.strip()          # se lleva tambien el \r de Windows
            if not linea or linea.startswith("#") or "=" not in linea:
                continue
            nombre, valor = linea.split("=", 1)
            nombre, valor = nombre.strip(), valor.strip()
            if len(valor) >= 2 and valor[0] == valor[-1] and valor[0] in "\"'":
                valor = valor[1:-1]
            if not nombre.isidentifier():
                print(f"[config] {ruta.name}:{numero}: '{nombre}' no es un nombre "
                      f"de variable valido; se ignora")
                continue
            valores[nombre] = valor
    return valores

RAIZ = Path(env.subst("$PROJECT_DIR"))
ARCHIVO_ENV = RAIZ / ".env"
del_archivo = leer_archivo_env(ARCHIVO_ENV)

# El entorno manda sobre el archivo. Asi el flujo de trabajo sigue funcionando
# igual -no tiene .env- y quien quiera probar un valor distinto puede exportarlo
# sin tocar el archivo.
config = dict(del_archivo)
config.update({n: v for n, v in os.environ.items() if v.strip()})

def origen(nombre):
    if os.environ.get(nombre, "").strip():
        return "entorno"
    return ARCHIVO_ENV.name

# ---------------------------------------------------------------------------
# La configuracion que el firmware necesita si o si
# ---------------------------------------------------------------------------

OBLIGATORIAS = {
    "COUNTRY": "texto",
    "STATE": "texto",
    "CITY": "texto",
    "MQTT_SERVER": "texto",
    "MQTT_PORT": "numero",
    "MQTT_USER": "texto",
    "MQTT_PASSWORD": "texto",
}

# ---------------------------------------------------------------------------
# La que es util pero el firmware sabe vivir sin ella
# ---------------------------------------------------------------------------
#
# WIFI_SSID y WIFI_PASSWORD estan aqui y no entre las obligatorias, y el motivo
# es de diseno, no de comodidad. La red es lo unico que cambia de un dispositivo
# a otro: cada placa queda instalada en un sitio distinto, con una red distinta.
# Por eso el firmware trae portal cautivo: en el primer arranque, si la NVS esta
# vacia, levanta un punto de acceso, el instalador escribe ahi el nombre y la
# clave de la red de ese sitio, y quedan guardadas en la NVS. Una actualizacion
# remota no las toca, de modo que el dispositivo sigue leyendo las suyas.
#
# Fijarlas en la compilacion tiene ademas un coste que no se ve: las credenciales
# se compilan como cadenas, asi que el binario publicado las lleva en claro.
# Quien descargue un firmware del repositorio -o vuelque la memoria de una placa-
# se lleva la clave de esa red. Poner una sola red para toda la flota reparte esa
# clave entre todos y no sirve a ninguno.
#
# Siguen admitidas para un caso concreto: la placa del banco de pruebas, que
# siempre esta en la misma red y donde ahorra abrir el portal en cada borrado de
# la NVS. Cuando las dos estan definidas, se marca WIFI_DESDE_ENTORNO y el
# firmware las usa como reserva si las guardadas dejan de conectar.

OPCIONALES = {
    "WIFI_SSID": "texto",       # red de reserva; lo normal es el portal cautivo
    "WIFI_PASSWORD": "texto",   # su clave; no se imprime en el registro
    "I2C_SDA": "numero",    # pin SDA del bus I2C
    "I2C_SCL": "numero",    # pin SCL del bus I2C
    "OTA_MODEL": "texto",   # modelo de placa en el canal flota/<modelo>/ota
    # La version que el binario declara tener. El flujo de trabajo la rellena
    # con la etiqueta; en el escritorio no existe, y entonces vale el respaldo
    # de include/version_firmware.h.
    "FIRMWARE_VERSION": "texto",
}

def definir(nombre, valor, tipo):
    if tipo == "numero":
        try:
            int(valor)
        except ValueError:
            return f"'{valor}' no es un numero"
        env.Append(CPPDEFINES=[(nombre, valor)])
    else:
        env.Append(CPPDEFINES=[(nombre, env.StringifyMacro(valor))])
    return None

faltan, malos = [], []
for nombre, tipo in OBLIGATORIAS.items():
    valor = config.get(nombre, "").strip()
    if not valor:
        faltan.append(nombre)
        continue
    problema = definir(nombre, valor, tipo)
    if problema:
        malos.append(f"{nombre}: {problema}")
    else:
        # El valor no se imprime: entre estas variables hay dos contrasenas y
        # el registro de una compilacion en la nube es publico.
        print(f"[config] {nombre} <- {origen(nombre)}")

if faltan or malos:
    print("")
    print("=" * 72)
    print("  LA CONFIGURACION DEL FIRMWARE ESTA INCOMPLETA")
    print("=" * 72)
    if faltan:
        print("  Faltan estas variables: " + ", ".join(faltan))
    for m in malos:
        print(f"  Valor invalido -> {m}")
    print("")
    if not ARCHIVO_ENV.exists():
        print(f"  No existe {ARCHIVO_ENV}.")
        print("  Copie .env.template como .env y escriba ahi sus valores:")
        print("")
        print("      cp .env.template .env        (en Windows: copy .env.template .env)")
    else:
        print(f"  El archivo {ARCHIVO_ENV.name} existe, pero no trae esas variables.")
        print("  Compruebe que cada linea tenga la forma NOMBRE=valor, sin espacios")
        print("  alrededor del signo igual, y que el archivo no se haya guardado como")
        print("  .env.txt.")
    print("")
    print("  No hace falta exportar nada ni ejecutar ningun guion aparte: este")
    print("  archivo se lee solo en cada compilacion.")
    print("=" * 72)
    print("")
    sys.exit(1)

# El bucle de las opcionales imprime el valor, que para un pin o un modelo de
# placa es justo lo que hace falta ver. Para una contrasena no: el registro de
# una compilacion en la nube es publico.
SIN_IMPRIMIR_VALOR = {"WIFI_PASSWORD"}

for nombre, tipo in OPCIONALES.items():
    valor = config.get(nombre, "").strip()
    if not valor:
        continue
    problema = definir(nombre, valor, tipo)
    if problema:
        print(f"[config] {nombre}: {problema}; se ignora")
    elif nombre in SIN_IMPRIMIR_VALOR:
        print(f"[config] {nombre} <- {origen(nombre)}")
    else:
        print(f"[config] {nombre}={valor} <- {origen(nombre)}")

# La reserva del firmware son las dos juntas o ninguna. Una sola no conecta a
# nada, y dejarla pasar en silencio llevaria a buscar el fallo en la placa.
tiene_ssid = bool(config.get("WIFI_SSID", "").strip())
tiene_clave = bool(config.get("WIFI_PASSWORD", "").strip())
if tiene_ssid and tiene_clave:
    env.Append(CPPDEFINES=["WIFI_DESDE_ENTORNO"])
    print("[add_env_defines] red de reserva compilada en el binario")
elif tiene_ssid or tiene_clave:
    falta = "WIFI_PASSWORD" if tiene_ssid else "WIFI_SSID"
    print(f"[add_env_defines] hay media red de reserva: falta {falta}. "
          "No se compila ninguna; el dispositivo usara su portal cautivo")
else:
    print("[add_env_defines] sin red de reserva; cada dispositivo usa su portal "
          "cautivo y lo que tenga guardado en la NVS")

# ROOT_CA no puede viajar como "-D": un certificado tiene saltos de linea y el
# escapado de los defines no los soporta. Antes se descartaba, y ese descarte
# era silencioso: quien configuraba el secret veia la compilacion en verde y se
# quedaba con el certificado de Let's Encrypt que trae secrets.cpp. Si su broker
# usaba otra autoridad, el fallo aparecia mucho despues, en la placa, como un
# error de TLS sin relacion aparente.
#
# Ahora se escribe en una cabecera generada, como literal de cadena en crudo,
# que es la forma de meter saltos de linea en C++ sin escaparlos. Tiene que ser
# una variable y no otro "#define": el preprocesador termina cada directiva en
# el primer salto de linea, de modo que un literal en crudo dentro de un
# "#define" queda sin cerrar. La marca ROOT_CA_DESDE_ENTORNO le dice a
# secrets.cpp que incluya la cabecera.
# La clave publica con la que el dispositivo comprueba la firma del binario.
# Tiene el mismo problema que ROOT_CA y se resuelve igual: es un PEM con saltos
# de linea, de modo que no cabe en un "-D". Si no se define, vale la que trae
# libfirma.cpp, que es la del par de claves de esta serie.
#
# La clave publica no es un secreto: sirve para comprobar firmas, no para
# hacerlas. Se puede dejar en el repositorio a la vista. La privada es la que
# vive en un secret y no sale del flujo de trabajo.
clave = config.get("OTA_PUBLIC_KEY", "").strip().strip('"')
if not clave:
    print("[add_env_defines] OTA_PUBLIC_KEY sin definir; se usa la de libfirma.cpp")
elif "BEGIN PUBLIC KEY" not in clave:
    print("[add_env_defines] OTA_PUBLIC_KEY no parece una clave publica PEM; se ignora")
else:
    pem_clave = clave.replace("\\n", "\n").strip()
    destino_clave = os.path.join(env.subst("$PROJECT_INCLUDE_DIR"), "clave_ota_env.h")
    with open(destino_clave, "w", encoding="utf-8") as f:
        f.write("// Generado por scripts/add_env_defines.py en cada compilacion.\n")
        f.write("// No editarlo y no versionarlo.\n")
        f.write("#pragma once\n")
        f.write('static const char CLAVE_OTA_ENV[] = R"PEM(' + pem_clave + '\n)PEM";\n')
    env.Append(CPPDEFINES=["CLAVE_OTA_DESDE_ENTORNO"])
    print("[add_env_defines] OTA_PUBLIC_KEY tomada del entorno")

ca = config.get("ROOT_CA", "").strip().strip('"')
if not ca:
    print("[add_env_defines] ROOT_CA sin definir; se usa el de secrets.cpp")
elif "BEGIN CERTIFICATE" not in ca:
    print("[add_env_defines] ROOT_CA no parece un certificado PEM; se ignora")
else:
    # El .env y los secrets guardan el PEM en una sola linea con "\n" literales.
    # Un PEM con saltos de verdad tambien vale: esto no lo estropea.
    pem = ca.replace("\\n", "\n").strip()
    destino = os.path.join(env.subst("$PROJECT_INCLUDE_DIR"), "root_ca_env.h")
    with open(destino, "w", encoding="utf-8") as f:
        f.write("// Generado por scripts/add_env_defines.py en cada compilacion.\n")
        f.write("// No editarlo y no versionarlo.\n")
        f.write("#pragma once\n")
        f.write('static const char ROOT_CA_ENV[] = R"PEM(' + pem + '\n)PEM";\n')
    env.Append(CPPDEFINES=["ROOT_CA_DESDE_ENTORNO"])
    certificados = pem.count("BEGIN CERTIFICATE")
    print(f"[add_env_defines] ROOT_CA tomado del entorno "
          f"({certificados} certificado{'s' if certificados != 1 else ''})")
