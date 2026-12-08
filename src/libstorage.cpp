#include <Arduino.h>
#include <Preferences.h>
#include <libstorage.h>
#include <version_firmware.h>

static const char* kNamespace = "cred";
static const char* kWiFiSsidKey = "wifi_ssid";
static const char* kWiFiPwdKey  = "wifi_pwd";

bool saveWiFiCredentials(const String &ssid, const String &password) {
  if (ssid.length() == 0) return false;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString(kWiFiSsidKey, ssid) > 0;
  ok = ok && (prefs.putString(kWiFiPwdKey, password) >= 0);
  prefs.end();
  return ok;
}

bool loadWiFiCredentials(String &outSsid, String &outPassword) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return false;
  String s = prefs.getString(kWiFiSsidKey, "");
  String p = prefs.getString(kWiFiPwdKey,  "");
  prefs.end();
  if (s.length() == 0) return false;
  outSsid = s;
  outPassword = p;
  return true;
}

bool clearWiFiCredentials() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.remove(kWiFiSsidKey);
  ok = prefs.remove(kWiFiPwdKey) || ok;
  prefs.end();
  return ok;
}

bool hasWiFiCredentials() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return false;
  String s = prefs.getString(kWiFiSsidKey, "");
  prefs.end();
  return s.length() > 0;
}

// Funciones para guardar/cargar la versi?n del firmware
static const char* kFirmwareVersionKey = "fw_version";

bool saveFirmwareVersion(const String &version) {
  if (version.length() == 0) return false;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString(kFirmwareVersionKey, version) > 0;
  prefs.end();
  return ok;
}

bool loadFirmwareVersion(String &outVersion) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return false;
  String v = prefs.getString(kFirmwareVersionKey, "");
  prefs.end();
  if (v.length() == 0) return false;
  outVersion = v;
  return true;
}

// La version que el dispositivo declara tener.
//
// Vive en la memoria no volatil: ahi la escribe la actualizacion remota al
// terminar, y de ahi se lee en cada arranque. La constante solo se usa la
// primera vez, cuando esa casilla todavia esta vacia; de donde sale lo explica
// include/version_firmware.h.

String getFirmwareVersion() {
  String version;
  if (loadFirmwareVersion(version)) {
    return version;
  }
  String defaultVersion = String(FIRMWARE_VERSION);
  saveFirmwareVersion(defaultVersion); // Queda guardada para los arranques siguientes
  return defaultVersion;
}

// ---------------------------------------------------------------------------
// El estado de una actualizacion que todavia no se da por buena.
//
// La version no pasa a ser la instalada en el momento de grabarla. Entre que el
// binario queda escrito y que el dispositivo demuestra que ese binario funciona
// hay un reinicio, y en ese reinicio puede no volver. Por eso hay tres casillas
// y no una:
//
//   fw_version    la que corre y ya se dio por buena
//   fw_pendiente  la que se acaba de grabar y esta en periodo de prueba
//   fw_rechazada  la que no supero la prueba y no se vuelve a instalar
//
// Sin la tercera, el aviso retenido del broker reinstalaria en bucle la version
// que ya se reverso una vez.
// ---------------------------------------------------------------------------
static const char* kVersionPendienteKey = "fw_pendiente";
static const char* kVersionRechazadaKey = "fw_rechazada";
static const char* kPruebaReversionKey  = "ota_prueba";

bool saveVersionPendiente(const String &version) {
  if (version.length() == 0) return false;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString(kVersionPendienteKey, version) > 0;
  prefs.end();
  return ok;
}

String loadVersionPendiente() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return String("");
  String v = prefs.getString(kVersionPendienteKey, "");
  prefs.end();
  return v;
}

bool clearVersionPendiente() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.remove(kVersionPendienteKey);
  prefs.end();
  return ok;
}

bool saveVersionRechazada(const String &version) {
  if (version.length() == 0) return false;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString(kVersionRechazadaKey, version) > 0;
  prefs.end();
  return ok;
}

String loadVersionRechazada() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return String("");
  String v = prefs.getString(kVersionRechazadaKey, "");
  prefs.end();
  return v;
}

// El aviso puede pedir que la proxima version se niegue a confirmarse, para
// comprobar la reversion en una placa de verdad sin tener que estropear un
// binario. Es de un solo uso: la version que lo lee lo borra, de modo que un
// reinicio no repite la prueba.
bool guardarPruebaDeReversion() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putBool(kPruebaReversionKey, true);
  prefs.end();
  return ok;
}

bool tomarPruebaDeReversion() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool pedida = prefs.getBool(kPruebaReversionKey, false);
  if (pedida) prefs.remove(kPruebaReversionKey);
  prefs.end();
  return pedida;
}

// ---------------------------------------------------------------------------
// El estado de una actualizacion que todavia no se da por buena.
//
// La version no pasa a ser la instalada en el momento de grabarla. Entre que el
// binario queda escrito y que el dispositivo demuestra que ese binario funciona
// hay un reinicio, y en ese reinicio puede no volver. Por eso hay tres casillas
// y no una:
//
//   fw_version    la que corre y ya se dio por buena
//   fw_pendiente  la que se acaba de grabar y esta en periodo de prueba
//   fw_rechazada  la que no supero la prueba y no se vuelve a instalar
//
// Sin la tercera, el aviso retenido del broker reinstalaria en bucle la version
// que ya se reverso una vez.
// ---------------------------------------------------------------------------
static const char* kVersionPendienteKey = "fw_pendiente";
static const char* kVersionRechazadaKey = "fw_rechazada";
static const char* kPruebaReversionKey  = "ota_prueba";

bool saveVersionPendiente(const String &version) {
  if (version.length() == 0) return false;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString(kVersionPendienteKey, version) > 0;
  prefs.end();
  return ok;
}

String loadVersionPendiente() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return String("");
  String v = prefs.getString(kVersionPendienteKey, "");
  prefs.end();
  return v;
}

bool clearVersionPendiente() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.remove(kVersionPendienteKey);
  prefs.end();
  return ok;
}

bool saveVersionRechazada(const String &version) {
  if (version.length() == 0) return false;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putString(kVersionRechazadaKey, version) > 0;
  prefs.end();
  return ok;
}

String loadVersionRechazada() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) return String("");
  String v = prefs.getString(kVersionRechazadaKey, "");
  prefs.end();
  return v;
}

// El aviso puede pedir que la proxima version se niegue a confirmarse, para
// comprobar la reversion en una placa de verdad sin tener que estropear un
// binario. Es de un solo uso: la version que lo lee lo borra, de modo que un
// reinicio no repite la prueba.
bool guardarPruebaDeReversion() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool ok = prefs.putBool(kPruebaReversionKey, true);
  prefs.end();
  return ok;
}

bool tomarPruebaDeReversion() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  bool pedida = prefs.getBool(kPruebaReversionKey, false);
  if (pedida) prefs.remove(kPruebaReversionKey);
  prefs.end();
  return pedida;
}
