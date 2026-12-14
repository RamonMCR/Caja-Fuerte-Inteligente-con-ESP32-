// ============================================================================
// CREDENCIALES OBLIGATORIAS DE BLYNK 
// ============================================================================
#define BLYNK_TEMPLATE_ID "TMPLxxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "Caja Fuerte Inteligente"
#define BLYNK_AUTH_TOKEN "BLYNK_AUTH_TOKEN"
#define BLYNK_PRINT Serial

// ============================================================================
// CONFIGURACIÓN INICIAL
// ============================================================================
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <ESP32Servo.h>
#include <Adafruit_Fingerprint.h>
#include "mbedtls/md.h"

// ============================================================================
// 1. CONFIGURACIÓN DE RED 
// ============================================================================
char ssid[] = "NOMBRE_DE_RED_WIFI";
char pass[] = "CONTRASENA_DE_RED_WIFI";

// ============================================================================
// 2. CONFIGURACIÓN DE HARDWARE Y PINES
// ============================================================================
const int PIN_BUZZER = 23; // Pin Buzzer
const int PIN_SERVO  = 4;  // Pin Servomotor 

// Instancia de Servomotor y límites PWM
Servo cerrojoServo;
const int POS_BLOQUEADO = 45;
const int POS_DESBLOQUEADO = 135;

// Instancia del Sensor Biométrico AS608 (UART2: RX2 = GPIO 16, TX2 = GPIO 17)
HardwareSerial mySerial(2);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// ============================================================================
// 3. CÓDIGO DE SEGURIDAD Y MÁQUINA DE ESTADOS (FSM)
// ============================================================================
// Hash SHA-256 precalculado del PIN de emergencia 
const String HASH_PIN_MAESTRO = "03ac674216f3e15c761ee1a5e255f067953623c8b388b4459e13f978d7c846f4";

enum Estado {
  ESTADO_REPOSO,
  ESTADO_VERIFICACION,
  ESTADO_ACCESO_CONCEDIDO,
  ESTADO_ALERTA_BLOQUEO
};

Estado estadoActual = ESTADO_REPOSO;
int intentosFallidos = 0;
const int MAX_INTENTOS = 3;
unsigned long tiempoEstado = 0;

// ============================================================================
// FUNCIONES DE CRIPTOGRAFÍA
// ============================================================================

// Calcular el Hash SHA-256 mediante el motor criptográfico por hardware del ESP32
String obtenerSHA256(String texto) {
  byte shaResult[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_type_t md_type = MBEDTLS_MD_SHA256;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 0);
  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, (const unsigned char*) texto.c_str(), texto.length());
  mbedtls_md_finish(&ctx, shaResult);
  mbedtls_md_free(&ctx);
  String hashCadena = "";
  for (int i = 0; i < 32; i++) {
    char buffer[3];
    sprintf(buffer, "%02x", shaResult[i]);
    hashCadena += buffer;
  }
  return hashCadena;
}

// ============================================================================
// FUNCIONES AUDITIVAS Y CONTROL DEL SERVO
// ============================================================================
void tonoExito() {
  digitalWrite(PIN_BUZZER, HIGH); delay(100);
  digitalWrite(PIN_BUZZER, LOW);  delay(100);
  digitalWrite(PIN_BUZZER, HIGH); delay(200);
  digitalWrite(PIN_BUZZER, LOW);
}

void tonoError() {
  digitalWrite(PIN_BUZZER, HIGH); delay(400);
  digitalWrite(PIN_BUZZER, LOW);
}

void tonoCierre() {
  digitalWrite(PIN_BUZZER, HIGH); delay(80);
  digitalWrite(PIN_BUZZER, LOW);  delay(80);
  digitalWrite(PIN_BUZZER, HIGH); delay(80);
  digitalWrite(PIN_BUZZER, LOW);
}

void transicionA(Estado nuevoEstado) {
  estadoActual = nuevoEstado;
  tiempoEstado = millis();

  switch (estadoActual) {
    case ESTADO_REPOSO:
      Serial.println("\n-> Estado Actual: [REPOSO] - Cerrojo bloqueado (45 deg). Esperando Huella o PIN...");
      cerrojoServo.write(POS_BLOQUEADO);
      break;
    case ESTADO_VERIFICACION:
      Serial.println("-> Estado Actual: [VERIFICACIÓN] - Evaluando credenciales SHA-256...");
      break;
    case ESTADO_ACCESO_CONCEDIDO:
      Serial.println("-> Estado Actual: [ACCESO CONCEDIDO] - Cerrojo desbloqueado (135 deg).");
      cerrojoServo.write(POS_DESBLOQUEADO);
      break;
    case ESTADO_ALERTA_BLOQUEO:
      Serial.println("-> Estado Actual: [ALERTA / BLOQUEO] - ¡Sistema Bloqueado por Seguridad!");
      cerrojoServo.write(POS_BLOQUEADO);
      break;
  }
}

// Escaneo no bloqueante del Sensor Biométrico AS608
int obtenerIDHuella() {
  uint8_t p = finger.getImage();
  if (p != FINGERPRINT_OK) return -1;

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) return -1;

  p = finger.fingerFastSearch();
  if (p == FINGERPRINT_OK) {
    return finger.fingerID; // Devuelve el ID registrado 
  } else if (p == FINGERPRINT_NOTFOUND) {
    return 0; // Huella no registrada / Desconocida
  }
  return -1;
}

// Lógica para registrar un error y verificar el límite de intentos
void procesarIntentoFallido(String fuenteError) {
  intentosFallidos++;
  Serial.printf("✖ ACCESO DENEGADO (%s). Intentos acumulados: %d/%d\n", fuenteError.c_str(), intentosFallidos, MAX_INTENTOS);
  tonoError();

  if (intentosFallidos >= MAX_INTENTOS) {
    Serial.println("⚠ ¡LÍMITE MÁXIMO DE INTENTOS FALLIDOS ALCANZADO!");
    transicionA(ESTADO_ALERTA_BLOQUEO);
    Blynk.logEvent("acceso_no_autorizado", "ALERTA CRÍTICA: 3 intentos fallidos detectados (" + fuenteError + "). Sistema bloqueado.");
  } else {
    transicionA(ESTADO_REPOSO);
  }
}
// ============================================================================
// RECEPCIÓN DE COMANDOS DESDE LA APP BLYNK (VIRTUAL PIN V1)
// ============================================================================
BLYNK_WRITE(V1) {
  String entradaPIN = param.asStr();
  entradaPIN.trim();

  if (estadoActual == ESTADO_REPOSO && entradaPIN.length() > 0) {
    transicionA(ESTADO_VERIFICACION);
    Serial.println("[PIN RECIBIDO VÍA BLYNK IoT App]: " + entradaPIN);
    
    String hashCalculado = obtenerSHA256(entradaPIN);
    Serial.println("[HASH CALCULADO SHA-256]: " + hashCalculado);

    if (hashCalculado == HASH_PIN_GUARDADO) {
      Serial.println("✔ PIN Correcto. Hash coincidente.");
      intentosFallidos = 0;
      tonoExito();
      transicionA(ESTADO_ACCESO_CONCEDIDO);
      Blynk.logEvent("acceso_autorizado", "Caja Fuerte: Acceso concedido mediante PIN enviado desde la app Blynk IoT.");
    } else {
      procesarIntentoFallido("PIN Erróneo recibido vía Blynk App");
    }
  }
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  pinMode(PIN_BUZZER, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=======================================================");
  Serial.println(" --- CÓDIGO MAESTRO FINAL: CAJA FUERTE INTELIGENTE --- ");
  Serial.println("=======================================================");

  // 1. Inicialización de Servomotor (PWM en GPIO 4)
  ESP32PWM::allocateTimer(0);
  cerrojoServo.setPeriodHertz(50);
  cerrojoServo.attach(PIN_SERVO, 500, 2400);
  cerrojoServo.write(POS_BLOQUEADO);

  // 2. Inicialización del Sensor Biométrico AS608 (GPIO 16 RX / GPIO 17 TX)
  mySerial.begin(57600, SERIAL_8N1, 16, 17);
  finger.begin(57600);
  if (finger.verifyPassword()) {
    Serial.println("[AS608]: Sensor Biometrico detectado correctamente.");
  } else {
    Serial.println("[AS608]: ¡ERROR! No se encuentra el sensor AS608. Revisa las conexiones UART.");
  }

  // 3. Conexión Wi-Fi
  Serial.print("[Blynk IoT]: Conectando a la red y a la nube de Blynk...");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, password);
  Serial.println("\n[Blynk IoT]: ¡Conexion exitosa con la nube!");

  transicionA(ESTADO_REPOSO);
}

// ============================================================================
// LOOP PRINCIPAL
// ============================================================================
void loop() {
  // Mantiene la comunicación bidireccional continua con la app móvil de Blynk
  Blynk.run();
  switch (estadoActual) {

    case ESTADO_REPOSO: {
      // --- CANAL A: LECTURA DEL SENSOR BIOMÉTRICO (AS608) ---
      int idHuella = obtenerIDHuella();
      if (idHuella > 0) {
        // Huella Válida Reconocida
        transicionA(ESTADO_VERIFICACION);
        Serial.printf("✔ Huella autorizada detectada (ID #%d).\n", idHuella);
        intentosFallidos = 0;
        tonoExito();
        transicionA(ESTADO_ACCESO_CONCEDIDO);
        Blynk.logEvent("acceso_autorizado", "Caja Fuerte: Acceso concedido mediante huella dactilar autorizada (ID #" + String(idHuella) + ").");
      } 
      else if (idHuella == 0) {
        // Huella No Registrada
        transicionA(ESTADO_VERIFICACION);
        procesarIntentoFallido("Huella Dactilar Desconocida");
      }

      // --- CANAL B: LECTURA DE PIN VÍA MONITOR SERIE (SHA-256) ---
      if (Serial.available() > 0) {
        String entradaPIN = Serial.readStringUntil('\n');
        entradaPIN.trim();

        if (entradaPIN.length() > 0) {
          transicionA(ESTADO_VERIFICACION);
          Serial.println("[PIN INGRESADO]: " + entradaPIN);
          String hashCalculado = obtenerSHA256(entradaPIN);
          Serial.println("[HASH CALCULADO]: " + hashCalculado);

          if (hashCalculado == HASH_PIN_GUARDADO) {
            Serial.println("✔ PIN Correcto. Hash coincidente.");
            intentosFallidos = 0;
            tonoExito();
            transicionA(ESTADO_ACCESO_CONCEDIDO);
            Blynk.logEvent("acceso_autorizado", "Caja Fuerte: Acceso concedido mediante PIN de emergencia.");
          } else {
            procesarIntentoFallido("PIN de Emergencia Erróneo");
          }
        }
      }
      break;
    }

    case ESTADO_VERIFICACION:
      break;

    case ESTADO_ACCESO_CONCEDIDO:
      // Mantiene el cerrojo abierto por 5 segundos y se re-bloquea automáticamente
      if (millis() - tiempoEstado >= 5000) {
        Serial.println("\n[TIEMPO]: Re-bloqueo automático activado.");
        tonoCierre();
        transicionA(ESTADO_REPOSO);
      }
      break;

    case ESTADO_ALERTA_BLOQUEO:
      // Genera patrón de alarma en GPIO 23 durante 8 segundos
      if (millis() - tiempoEstado < 8000) {
        digitalWrite(PIN_BUZZER, HIGH); delay(150);
        digitalWrite(PIN_BUZZER, LOW);  delay(150);
      } else {
        Serial.println("\n[SEGURIDAD]: Fin del periodo de bloqueo. Reiniciando intentos.");
        intentosFallidos = 0;
        transicionA(ESTADO_REPOSO);
      }
      break;
  }
}
