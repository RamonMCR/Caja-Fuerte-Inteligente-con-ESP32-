# 🔐 Caja Fuerte Inteligente con ESP32 (IoT & Seguridad Embebida)

Sistema de control de acceso y resguardo físico basado en el microcontrolador **ESP32**, que integra **autenticación multifactor** (biometría dactilar local + PIN remoto cifrado con **SHA-256**), máquina de estados finitos y monitoreo con alertas *push* críticas en tiempo real mediante **Blynk IoT**.

---

## 🚀 Características Principales

* **Autenticación Multifactor (2FA):** Apertura física mediante lector biométrico óptico **AS608** o ingreso remoto de PIN desde la aplicación móvil **Blynk IoT** (Pin Virtual `V1`).
* **Ciberseguridad Aplicada (SHA-256):** Procesamiento criptográfico nativo mediante `mbedtls` que convierte el PIN en un resumen hexadecimal de 64 caracteres, evitando almacenar o evaluar contraseñas en texto plano.
* **Máquina de Estados Finitos (FSM):** Control determinista entre los estados de *Reposo*, *Verificación*, *Acceso Concedido* y *Alerta/Bloqueo*.
* **Protección Anti-Intrusión:** Tras **3 intentos fallidos consecutivos** (huella no registrada o PIN erróneo), el sistema bloquea el mecanismo, activa una alarma acústica disuasoria de 8 segundos y envía una notificación *push* crítica al propietario.
* **Etapa de Potencia Independiente:** Alimentación externa regulada de **5 V / 2 A** para el servomotor **MG995**, evitando reinicios por caída de tensión (*brownout*) en el ESP32.

---

## 🏗️ Arquitectura del Sistema y Flujo de Estados

### Diagrama de Bloques Funcional
![Diagrama de Bloques](Hardware/diagrama_bloques.png)

### Máquina de Estados Finitos (Firmware)
![Diagrama de Estados](Hardware/diagrama_estados.png)

---

## 🔌 Hardware y Conexiones

### Diagrama Esquemático (Wokwi)
![Esquemático del Circuito](Diagrama_Wokwi/Diagrama_Circuito_Wokwi.jpg)

### Mapa de Pines (ESP32 NodeMCU-32S)

| Componente | Pin del Componente | Pin del ESP32 | Protocolo / Tipo de Señal | Función |
| :--- | :--- | :--- | :--- | :--- |
| **Sensor Biométrico AS608** | `TX` | `GPIO 16 (RX2)` | UART2 (57600 bps) | Recepción de tramas biométricas |
| **Sensor Biométrico AS608** | `RX` | `GPIO 17 (TX2)` | UART2 (57600 bps) | Envío de comandos de lectura |
| **Sensor Biométrico AS608** | `VCC` / `GND` | `5V` / `GND` | Alimentación DC | Energía del procesador óptico |
| **Servomotor MG995** | Señal (Naranja) | `GPIO 4` | PWM | Control de ángulo ($45^\circ$ cerrado / $135^\circ$ abierto) |
| **Servomotor MG995** | `VCC` / `GND` | Fuente Ext. `5V 2A` | Potencia DC | Torque mecánico del pestillo (tierra común con ESP32) |
| **Buzzer Activo 5V** | Positivo (`+`) | `GPIO 23` | Salida Digital | Tonos de confirmación, error y alarma |

---

## 📂 Estructura del Repositorio

* **`Firmware/`**: Código fuente en C++ para Arduino IDE (sanitizado y comentado).
* **`Hardware/`**: Diagramas de arquitectura, máquina de estados y esquemático electrónico.
* **`Simulación/`**: Archivos descomprimidos del proyecto virtual en Wokwi (`diagram.json`, `sketch.ino`, `libraries.txt`).
* **`Documentación/`**: Reporte técnico completo en formato PDF con metodología, validación y conclusiones.

---

## ⚙️ Instalación y Configuración Rápida

1. **Dependencias en Arduino IDE:** Instala las librerías `Blynk`, `ESP32Servo` y `Adafruit Fingerprint Sensor Library`.
2. **Configuración en Blynk IoT:**
   * Crea una plantilla para hardware **ESP32** con conexión **Wi-Fi**.
   * Configura un *Datastream* en el Pin Virtual **`V1`** de tipo `String`.
   * Crea los eventos **`acceso_autorizado`** y **`acceso_no_autorizado`** (con límite de envío de `1 segundo` y notificación *push* crítica).
3. **Credenciales:** Edita las constantes `BLYNK_TEMPLATE_ID`, `BLYNK_AUTH_TOKEN`, `ssid`, `pass` y el `HASH_PIN_MAESTRO` en el archivo `.ino` antes de compilar.

---

## 🛠️ Lecciones Técnicas Aprendidas

* **Gestión de Potencia:** El accionamiento de servomotores de alto torque requiere una fuente externa dedicada (`5V / 2A`) compartiendo referencia `GND` con el microcontrolador.
* **Cuotas en Servicios IoT (*Rate Limits*):** Las cuentas gratuitas en la nube limitan el número máximo de eventos diarios (`logEvent`), por lo que en fase de pruebas deben espaciarse los disparos de alerta.

---

## 📄 Licencia

Distribuido bajo la licencia **MIT**. Consulta el archivo `LICENSE` para más información.
