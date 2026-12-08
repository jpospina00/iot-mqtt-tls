/*
 * The MIT License
 *
 * Copyright 2024 Alvaro Salazar <alvaro@denkitronik.com>.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include <libota.h>
#include <libiot.h>
#include <libstorage.h>
#include <libdisplay.h>
#include <libfirma.h>
// Para preguntar al gestor de arranque en que estado quedo la particion que se
// esta ejecutando, y para confirmarla o reversarla.
#include <esp_ota_ops.h>
#include <cstring>
#include <cstdlib>

#include <version_firmware.h>

// Version que se esta instalando y ultimo porcentaje que se pinto en la
// pantalla. Viven aqui porque el aviso de progreso de la biblioteca Update
// espera un puntero a funcion, y una funcion que captura variables no lo es.
static String versionEnCurso = "";
static int ultimoPorcentajePintado = -1;

// Estado del arranque en prueba. Se resuelve una sola vez por arranque.
static bool arranqueEnPrueba = false;
static bool arranqueResuelto = true;
static bool reversionPedida = false;
static unsigned long momentoDeArranque = 0;

// Version que se esta instalando y ultimo porcentaje que se pinto en la
// pantalla. Viven aqui porque el aviso de progreso de la biblioteca Update
// espera un puntero a funcion, y una funcion que captura variables no lo es.
static String versionEnCurso = "";
static int ultimoPorcentajePintado = -1;

// Estado del arranque en prueba. Se resuelve una sola vez por arranque.
static bool arranqueEnPrueba = false;
static bool arranqueResuelto = true;
static bool reversionPedida = false;
static unsigned long momentoDeArranque = 0;


/**
 * Configuración inicial de OTA
 */
void setupOTA(PubSubClient& client) {
    Serial.println("--- Configurando OTA ---");
    Serial.print("OTA_TOPIC definido: ");
    Serial.println(OTA_TOPIC);
    if (firmaHayClave()) {
        Serial.println("Comprobacion de la firma del binario: ACTIVADA");
    } else {
        Serial.println("Comprobacion de la firma del binario: SIN CLAVE PUBLICA");
        Serial.println("  Este firmware instalaria cualquier binario que le entreguen por una");
        Serial.println("  direccion valida. Para activarla, definir OTA_PUBLIC_KEY.");
    }
    
    // Inicializa la biblioteca Update
    Update.onProgress([](unsigned int progress, unsigned int total) {
        unsigned int porcentaje = total ? (progress * 100) / total : 0;
        Serial.printf("Progreso: %u%%\r", porcentaje);

        // La pantalla se repinta cada 5 %, no en cada trozo descargado: el bus
        // I2C es lento y dibujar cerca de mil veces alarga la descarga sin que
        // nadie note la diferencia.
        if ((int)porcentaje >= ultimoPorcentajePintado + 5 || porcentaje == 100) {
            ultimoPorcentajePintado = (int)porcentaje;
            displayOTA(versionEnCurso, (int)porcentaje);
        }
    });
    
    // Suscribe al tópico de OTA
    subscribeToOTATopic(client);
    
    Serial.println("--- OTA configurado ---");
}

/**
 * Suscribe al tópico de OTA
 */
void subscribeToOTATopic(PubSubClient & client) {
    // Verifica si el cliente MQTT está conectado
    if (!client.connected()) {
        Serial.println("Cliente MQTT no conectado. No se puede suscribir al tópico OTA.");
        return;
    }
    
    Serial.print("Intentando suscribirse a: '");
    Serial.print(OTA_TOPIC);
    Serial.println("'");
    
    // Suscribe con QoS 1 para asegurar la entrega
    bool result = client.subscribe(OTA_TOPIC, 1);
    if (result) {
        Serial.println("✓ Suscrito exitosamente al tópico OTA: " + String(OTA_TOPIC));
        // Procesar mensajes inmediatamente para confirmar suscripción
        client.loop();
        delay(50);
        Serial.println("✓ Procesamiento de mensajes después de suscripción OTA completado");
    } else {
        Serial.println("✗ Error al suscribirse al tópico OTA: " + String(OTA_TOPIC));
        Serial.print("Estado del cliente: ");
        Serial.println(client.state());
    }
}

/**
 * Verifica si hay actualizaciones disponibles
 * Procesa el mensaje JSON recibido en el tópico OTA
 */
void checkOTAUpdate(const char* payload) {
    Serial.println("Mensaje OTA recibido: " + String(payload));
    String currentVersion = getFirmwareVersion();
    Serial.print("Versión actual del firmware: ");
    Serial.println(currentVersion);
    
    // El aviso crecio: ademas de la version y la direccion firmada lleva la
    // firma del binario, que son 96 caracteres, y la tanda. Con los 512 bytes
    // de antes el documento ya no cabe, y ArduinoJson no se queja a medias:
    // falla entero con NoMemory y la actualizacion no ocurre. Va en el monton
    // y no en la pila porque la tarea que atiende al broker no tiene sitio
    // para dos kilobytes.
    DynamicJsonDocument doc(2048);
    DeserializationError error = deserializeJson(doc, payload);
    
    if (error) {
        Serial.print("Error al parsear JSON: ");
        Serial.println(error.c_str());
        return;
    }
    
    // Verifica si el JSON contiene la URL
    if (doc.containsKey("url")) {
        const char* url = doc["url"];
        const char* version = doc["version"] | "desconocida";
        
        String currentVersion = getFirmwareVersion();
        Serial.print("Versión actual: ");
        Serial.println(currentVersion);
        Serial.println("Versión anunciada: " + String(version));

        // El aviso se publica retenido, de modo que el broker lo entrega otra
        // vez en cada reconexión. Sin esta comparación el dispositivo volvería
        // a descargar e instalar el mismo binario en cada arranque, en bucle.
        if (strcmp(version, "desconocida") != 0 && currentVersion == String(version)) {
            Serial.println("Ya está instalada: no se hace nada");
            return;
        }

        // Una version que ya se reverso no se vuelve a instalar. El aviso sigue
        // retenido en el broker y se reentrega en cada reconexion, de modo que
        // sin esta comprobacion el dispositivo repetiria para siempre el ciclo
        // de descargar, probar, reversar y volver a descargar.
        String rechazada = loadVersionRechazada();
        if (rechazada.length() > 0 && rechazada == String(version)) {
            Serial.println("La versión " + rechazada + " ya falló su prueba de arranque en esta placa: no se reinstala");
            return;
        }

        // Las tandas. Sin campo en el aviso, el anuncio es para toda la flota.
        int tanda = doc["tanda"] | OTA_TANDAS;
        if (tanda < 1) tanda = 1;
        if (tanda > OTA_TANDAS) tanda = OTA_TANDAS;
        int miTanda = otaTandaDelDispositivo();
        if (miTanda >= tanda) {
            Serial.printf("El anuncio va por la tanda %d de %d y a esta placa le toca la %d: todavía no le corresponde\n",
                          tanda, OTA_TANDAS, miTanda + 1);
            return;
        }

        // La firma del binario. Una direccion firmada dice quien *entrega* el
        // archivo; la firma del binario dice quien lo *construyo*.
        //
        // Se exige solo si este firmware lleva clave publica. Sin clave no hay
        // comprobacion posible, y exigir una firma que nadie va a mirar seria
        // teatro: el dispositivo lo dice y sigue, que es lo que corresponde
        // mientras no se haya montado el par de claves.
        const char* firma = doc["firma"] | "";
        if (firmaHayClave() && firma[0] == '\0') {
            Serial.println("El aviso no trae la firma del binario: no se instala");
            Serial.println("Esta placa lleva clave publica, de modo que un aviso sin firma es un aviso que no puede comprobar");
            return;
        }
        if (!firmaHayClave() && firma[0] != '\0') {
            Serial.println("El aviso trae firma, pero este firmware no lleva clave publica: no se comprueba");
        }

        // Peticion de prueba de la reversion. Queda guardada para que la lea la
        // version que esta por instalarse, que es la que tiene que negarse.
        const char* prueba = doc["prueba"] | "";
        if (strcmp(prueba, "reversion") == 0) {
            Serial.println("El aviso pide probar la reversión: la versión que llega se negará a confirmarse");
            guardarPruebaDeReversion();
        }

        Serial.println("URL de actualización: " + String(url));

        // Lanza tarea OTA con URL, versión y firma
        startOTATask(url, version, firma);
    } else {
        Serial.println("Mensaje OTA inválido: No contiene URL");
    }
}


/**
 * Lanza la tarea OTA en otro núcleo
 */
void startOTATask(const char* url, const char* version, const char* firma) {
    // Crear estructura con datos para la tarea
    OTAData* otaData = (OTAData*)malloc(sizeof(OTAData));
    if (otaData == NULL) {
        Serial.println("Error: No se pudo asignar memoria para OTA");
        return;
    }
    
    // Hacer copias en heap para que sobrevivan en la tarea
    // Usar malloc + strcpy en lugar de strdup para mayor compatibilidad
    size_t urlLen = strlen(url) + 1;
    size_t versionLen = strlen(version) + 1;
    size_t firmaLen = strlen(firma) + 1;
    
    otaData->url = (char*)malloc(urlLen);
    otaData->version = (char*)malloc(versionLen);
    otaData->firma = (char*)malloc(firmaLen);
    
    if (otaData->url == NULL || otaData->version == NULL || otaData->firma == NULL) {
        Serial.println("Error: No se pudo asignar memoria para strings OTA");
        free(otaData->url);
        free(otaData->version);
        free(otaData->firma);
        free(otaData);
        return;
    }
    
    strcpy(otaData->url, url);
    strcpy(otaData->version, version);
    strcpy(otaData->firma, firma);

    xTaskCreatePinnedToCore(
        performOTAUpdateTask, // función
        "OTA_Task",           // nombre de la tarea
        8192,                 // tamaño del stack
        otaData,              // parámetro (puntero a estructura OTAData)
        1,                    // prioridad
        NULL,                 // handle
        1                     // núcleo (Core 1)
    );
}


/**
 * Suelta la memoria que startOTATask reservo para la tarea.
 *
 * Estaba repetida en los cinco caminos de salida de la funcion de abajo, que
 * es la forma mas comoda de olvidarse de uno.
 */
static void liberarDatosOTA(OTAData* datos) {
    // Por aqui salen los seis caminos de la tarea, el bueno y los cinco malos,
    // asi que es el sitio donde la pantalla vuelve al bucle principal.
    displayOTAFinalizada();

    if (datos == NULL) return;
    free(datos->url);
    free(datos->version);
    free(datos->firma);
    free(datos);
}

/**
 * Descarga el firmware nuevo y lo graba en la particion de reserva.
 *
 * Corre en su propia tarea porque la descarga tarda, y el bucle principal
 * tiene que seguir atendiendo al broker mientras tanto.
 */
void performOTAUpdateTask(void* parameter) {
    OTAData* otaData = (OTAData*)parameter;
    const char* url = otaData->url;
    const char* version = otaData->version;
    const char* firma = otaData->firma;

    Serial.println("Iniciando actualización OTA desde: " + String(url));
    Serial.println("Nueva versión: " + String(version));

    // Se exige HTTPS. Una actualizacion por HTTP la puede cambiar cualquiera
    // que este en el camino, y lo que se graba aqui es el programa entero: no
    // hay nada mas grave que el dispositivo pueda aceptar de un desconocido.
    if (strncmp(url, "https://", 8) != 0) {
        Serial.println("La dirección del firmware no es HTTPS; se descarta");
        liberarDatosOTA(otaData);
        vTaskDelete(NULL);
        return;
    }

    // El mismo certificado raíz con el que se habla al broker. Sin esta línea
    // la biblioteca acepta cualquier certificado, y entonces el HTTPS solo
    // cifra: no dice nada de con quién se está hablando.
    WiFiClientSecure cliente;
    cliente.setCACert(root_ca);

    HTTPClient http;
    if (!http.begin(cliente, url)) {
        Serial.println("No se pudo abrir la conexión con el almacenamiento");
        liberarDatosOTA(otaData);
        vTaskDelete(NULL);
        return;
    }
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        // Un 403 aquí suele significar que el objeto no es legible; un -1, que
        // la comprobación del certificado falló.
        Serial.printf("Error HTTP: %d\n", httpCode);
        http.end();
        liberarDatosOTA(otaData);
        vTaskDelete(NULL);
        return;
    }

    // getSize devuelve -1 cuando la respuesta viene troceada y el servidor no
    // anuncia el tamaño. Antes ese -1 se usaba como tope de un bucle con
    // contador sin signo, de modo que el tope se convertia en un numero
    // enorme y la descarga no terminaba nunca.
    int contentLength = http.getSize();
    bool tamanoConocido = contentLength > 0;
    if (tamanoConocido) {
        Serial.printf("Tamaño del firmware: %d bytes\n", contentLength);
    } else {
        Serial.println("El servidor no anuncia el tamaño; se descarga hasta que cierre");
    }

    if (!Update.begin(tamanoConocido ? (size_t)contentLength : UPDATE_SIZE_UNKNOWN)) {
        Serial.println("No hay espacio suficiente para la actualización");
        http.end();
        liberarDatosOTA(otaData);
        vTaskDelete(NULL);
        return;
    }

    // La pantalla pasa a mostrar el avance. Se pinta el 0 % antes de leer el
    // primer trozo para que quien mire la placa vea que algo empezo.
    versionEnCurso = String(version);
    ultimoPorcentajePintado = -1;
    displayOTA(versionEnCurso, 0);

    // El resumen del binario se calcula con los mismos trozos que se graban.
    // El binario pesa casi un megabyte: en la memoria del dispositivo no cabe
    // entero, de modo que no hay ningun momento en el que se pueda mirar
    // completo para resumirlo despues.
    const bool seComprueba = firmaHayClave() && firma[0] != '\0';
    if (seComprueba) firmaIniciar();

    uint8_t buff[OTA_BUFFER_SIZE] = { 0 };
    WiFiClient* stream = http.getStreamPtr();

    size_t written = 0;
    unsigned long ultimoByte = millis();

    while (http.connected() && (!tamanoConocido || written < (size_t)contentLength)) {
        size_t disponible = stream->available();
        if (disponible) {
            size_t aLeer = disponible < sizeof(buff) ? disponible : sizeof(buff);
            size_t leidos = stream->readBytes(buff, aLeer);

            if (Update.write(buff, leidos) != leidos) {
                Serial.println("Error al escribir en la memoria flash");
                Update.abort();
                http.end();
                liberarDatosOTA(otaData);
                vTaskDelete(NULL);
                return;
            }
            if (seComprueba) firmaAgregar(buff, leidos);
            written += leidos;
            ultimoByte = millis();
        } else if (millis() - ultimoByte > OTA_ESPERA_MAXIMA_MS) {
            // Sin este tope, un enlace que se corta a media descarga dejaba la
            // tarea dando vueltas para siempre, con la particion a medio
            // escribir y sin que nadie se enterara.
            Serial.printf("La descarga se quedó sin datos tras %lu s; se aborta\n",
                          OTA_ESPERA_MAXIMA_MS / 1000);
            Update.abort();
            http.end();
            liberarDatosOTA(otaData);
            vTaskDelete(NULL);
            return;
        }
        delay(1);  // respirito para el watchdog
    }

    // La firma se comprueba aqui, antes de Update.end(), y el orden no es un
    // detalle: end() es la llamada que marca la particion recien escrita como
    // la de arranque. Comprobar despues seria comprobar cuando el dispositivo
    // ya se habria reiniciado con ella.
    if (seComprueba) {
        if (!firmaValida(firma)) {
            Serial.println("La firma del binario no corresponde: no se instala");
            Serial.println("Resumen calculado: " + firmaResumenHex());
            Update.abort();
            http.end();
            liberarDatosOTA(otaData);
            vTaskDelete(NULL);
            return;
        }
        Serial.println("Resumen del binario descargado: " + firmaResumenHex());
    } else {
        Serial.println("Sin clave publica: se instala sin comprobar la firma del binario");
    }

    // Con el tamaño conocido se exige que no falte nada; sin él, se da por
    // terminada la descarga cuando el servidor cierra.
    if (Update.end(!tamanoConocido)) {
        Serial.printf("Actualización completada correctamente (%u bytes)\n",
                      (unsigned)written);

        // La version queda anotada como PENDIENTE y no como instalada. Entre
        // grabar el binario y comprobar que ese binario funciona hay un
        // reinicio, y de ese reinicio puede no volver: dar la version por
        // instalada ahora seria apuntar como cierto algo que todavia no se
        // sabe. La asciende la propia version nueva cuando se confirma.
        Serial.print("Versión pendiente de confirmación: ");
        Serial.println(version);
        if (saveVersionPendiente(String(version))) {
            Serial.println("Anotada como pendiente; la confirmará ella misma al arrancar");
        } else {
            Serial.println("Error al anotar la versión pendiente (continuando igualmente)");
        }

        http.end();
        liberarDatosOTA(otaData);
        delay(1000);
        ESP.restart();
    } else {
        Serial.println("Error al finalizar la actualización: " + String(Update.errorString()));
        http.end();
        liberarDatosOTA(otaData);
        vTaskDelete(NULL);
    }
}


// ---------------------------------------------------------------------------
// El arranque que se declara bueno.
//
// El gestor de arranque de la ESP32 admite marcar una particion como pendiente
// de comprobacion. Si el programa que acaba de instalarse no llama a la
// funcion que lo confirma, el siguiente reinicio arranca la particion
// anterior. Eso convierte una actualizacion defectuosa en un reinicio en vez
// de en un viaje con el cable.
//
// El nucleo de Arduino confirma la particion por su cuenta antes de que
// setup() corra, lo que deja el mecanismo puesto pero sin efecto: confirma una
// version que todavia no ha hecho nada. La forma de quedarse con la decision
// es redefinir verifyRollbackLater() para que devuelva cierto, que es un
// simbolo debil del nucleo, y confirmar aqui cuando haya algo que confirmar.
// Esa redefinicion esta en main.cpp.
// ---------------------------------------------------------------------------

int otaTandaDelDispositivo() {
    uint8_t mac[6] = { 0 };
    WiFi.macAddress(mac);
    // El ultimo byte de la MAC reparte la flota en tandas parejas, y lo hace
    // igual en todas partes: el dispositivo cae siempre en la misma tanda y
    // nadie tiene que llevar una lista de que placa va en cual.
    return mac[5] % OTA_TANDAS;
}

void otaRevisarArranque() {
    momentoDeArranque = millis();

    const esp_partition_t* corriendo = esp_ota_get_running_partition();
    esp_ota_img_states_t estado = ESP_OTA_IMG_UNDEFINED;
    esp_err_t leido = esp_ota_get_state_partition(corriendo, &estado);

    Serial.printf("Partición en ejecución: %s | tanda de esta placa: %d de %d\n",
                  corriendo ? corriendo->label : "desconocida",
                  otaTandaDelDispositivo() + 1, OTA_TANDAS);

    if (leido == ESP_OK && estado == ESP_OTA_IMG_PENDING_VERIFY) {
        arranqueEnPrueba = true;
        arranqueResuelto = false;
        // La peticion de prueba se lee una sola vez, aqui, y queda borrada: si
        // se leyera en cada vuelta del bucle serian miles de lecturas de la
        // memoria no volatil, y un reinicio repetiria la prueba sin que nadie
        // la hubiera vuelto a pedir.
        reversionPedida = tomarPruebaDeReversion();
        Serial.println("Este arranque está EN PRUEBA: si no se confirma, el gestor de arranque vuelve a la versión anterior");
        if (reversionPedida) {
            Serial.println("Y el aviso pidió probar la reversión, así que no se va a confirmar");
        }
        return;
    }

    arranqueEnPrueba = false;
    arranqueResuelto = true;

    // Si quedo una version pendiente y la que corre ya esta confirmada, la
    // pendiente no llego a confirmarse: o se nego, o entro en panico antes de
    // demostrar nada. En los dos casos el gestor de arranque volvio aqui.
    String pendiente = loadVersionPendiente();
    if (pendiente.length() > 0) {
        Serial.println("La versión " + pendiente + " no superó su prueba de arranque: el gestor de arranque volvió a esta");
        saveVersionRechazada(pendiente);
        clearVersionPendiente();
        Serial.println("Queda anotada como rechazada, de modo que el aviso retenido no la reinstala");
    }
}

void otaConfirmarArranque(bool trabajoHecho) {
    if (arranqueResuelto || !arranqueEnPrueba) return;

    if (reversionPedida) {
        Serial.println("Prueba de reversión: esta versión se declara mala y reinicia");
        String pendiente = loadVersionPendiente();
        if (pendiente.length() > 0) {
            saveVersionRechazada(pendiente);
            clearVersionPendiente();
        }
        arranqueResuelto = true;
        delay(200);  // que salga la linea por el puerto serie antes del reinicio
        esp_ota_mark_app_invalid_rollback_and_reboot();
        return;
    }

    // El plazo no es un adorno. Lo que se quiere atajar es un binario que no
    // arranca o que no se conecta, y ninguno de esos dos llega a contar dos
    // minutos de bucle. Negarse a confirmar por algo mas leve —una medicion
    // que no salio, un mensaje que no se publico— costaria una reversion donde
    // bastaba con esperar.
    bool porPlazo = (millis() - momentoDeArranque) > OTA_PLAZO_DE_CONFIRMACION_MS;
    if (!trabajoHecho && !porPlazo) return;

    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
        arranqueResuelto = true;
        String pendiente = loadVersionPendiente();
        if (pendiente.length() > 0) {
            // Ahora si: la version pendiente pasa a ser la instalada.
            saveFirmwareVersion(pendiente);
            clearVersionPendiente();
            Serial.println("Versión confirmada e instalada: " + pendiente);
        }
        Serial.printf("Arranque confirmado %s: la partición queda marcada como válida\n",
                      trabajoHecho ? "(midió y publicó)" : "(por plazo cumplido)");
    } else {
        Serial.println("No se pudo confirmar el arranque; se reintentará en la vuelta siguiente");
        arranqueResuelto = false;
    }
}
