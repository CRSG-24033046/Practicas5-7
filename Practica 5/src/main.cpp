#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal.h>

// -------------------------
// Configuración DS18B20
// -------------------------
#define DS18B20_PIN 4
OneWire oneWire(DS18B20_PIN);
DallasTemperature sensors(&oneWire);

// -------------------------
// Configuración LCD en Modo Paralelo (RS, E, D4, D5, D6, D7)
// -------------------------
LiquidCrystal lcd(13, 14, 27, 26, 25, 33);

// -------------------------
// Configuración de Potenciómetros (ADC1, solo entrada)
// -------------------------
const int PIN_POT_LL = 32; // Potenciómetro del nivel bajo (LL)
const int PIN_POT_HL = 35; // Potenciómetro del nivel alto (HL)

// Rango de ajuste de cada umbral (°C)
const float LL_MIN = 10.0;
const float LL_MAX = 30.0;
const float HL_MIN = 20.0;
const float HL_MAX = 40.0;

// Separación mínima entre LL y HL (°C)
const float GAP_MIN = 1.0;

// -------------------------
// Configuración de Actuadores (Relés NA en pines de Salida seguros)
// -------------------------
const int PIN_PELTIER = 18; // Pin para el relé NA de la Celda Peltier (Enfriamiento)
const int PIN_LAMPARA = 23; // Pin para el relé NA de la Lámpara (Calor)

// Variables de Umbrales (LL = Límite Inferior, HL = Límite Superior)
float tempLL = 22.0;
float tempHL = 28.0;

// Estado del ciclo térmico:
// 0 = Fase de Calentamiento (Lampara ON, Peltier OFF hasta llegar a HL)
// 1 = Fase de Enfriamiento (Peltier ON, Lampara OFF hasta bajar a LL)
int estadoCiclo = 0;

// Lee un potenciómetro (promediado) y lo convierte a temperatura
float leerPotencial(int pin, float minV, float maxV)
{
    long suma = 0;
    for (int i = 0; i < 16; i++) {
        suma += analogRead(pin);
    }
    float prom = suma / 16.0;
    return minV + (prom / 4095.0) * (maxV - minV);
}

// Actualiza un umbral en pasos de 0.5 °C con histéresis (evita parpadeo)
void actualizarUmbral(float &umbral, float lectura)
{
    if (fabs(lectura - umbral) >= 0.4) {
        umbral = round(lectura * 2.0) / 2.0;
    }
}

void leerUmbrales()
{
    actualizarUmbral(tempLL, leerPotencial(PIN_POT_LL, LL_MIN, LL_MAX));
    actualizarUmbral(tempHL, leerPotencial(PIN_POT_HL, HL_MIN, HL_MAX));

    // Garantiza que LL siempre quede por debajo de HL
    if (tempLL > tempHL - GAP_MIN) {
        tempLL = tempHL - GAP_MIN;
    }
}

void setup()
{
    Serial.begin(115200);

    // Inicializar sensor DS18B20
    sensors.begin();

    // Configuración de pines de actuadores como salida
    pinMode(PIN_PELTIER, OUTPUT);
    pinMode(PIN_LAMPARA, OUTPUT);

    // Estados iniciales (Apagados - Para relé NA con lógica Active LOW: HIGH = Apagado)
    digitalWrite(PIN_PELTIER, HIGH);
    digitalWrite(PIN_LAMPARA, HIGH);

    // Pines de potenciómetros como entrada
    pinMode(PIN_POT_LL, INPUT);
    pinMode(PIN_POT_HL, INPUT);

    // Lectura inicial de umbrales según la posición de los potenciómetros
    tempLL = round(leerPotencial(PIN_POT_LL, LL_MIN, LL_MAX) * 2.0) / 2.0;
    tempHL = round(leerPotencial(PIN_POT_HL, HL_MIN, HL_MAX) * 2.0) / 2.0;
    if (tempLL > tempHL - GAP_MIN) tempLL = tempHL - GAP_MIN;

    // Inicializar LCD en modo paralelo (16 columnas, 2 filas)
    lcd.begin(16, 2);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Control Termico");
    lcd.setCursor(0, 1);
    lcd.print("Iniciando...");

    delay(2000);
}

void loop()
{
    // Lectura de los umbrales desde los potenciómetros
    leerUmbrales();

    // Solicitar medición de temperatura al DS18B20
    sensors.requestTemperatures();
    float temperatura = sensors.getTempCByIndex(0);

    // Lógica de Ciclo Continuo (Máquina de Estados)
    if (temperatura != DEVICE_DISCONNECTED_C) {

        // Si la temperatura cae por debajo del nivel bajo, forzamos inicio de calentamiento
        if (temperatura <= tempLL) {
            estadoCiclo = 0; // Entra en modo Calentamiento
        }
        // Si la temperatura sube y alcanza o supera el nivel alto, cambiamos a enfriamiento
        else if (temperatura >= tempHL) {
            estadoCiclo = 1; // Entra en modo Enfriamiento
        }

        // Aplicar salidas según el estado actual del ciclo (nunca ambos prendidos)
        if (estadoCiclo == 0) {
            // Modo Calentamiento: Prende Lámpara, Apaga Peltier
            digitalWrite(PIN_LAMPARA, LOW);   // LOW = Encendido (Relé NA)
            digitalWrite(PIN_PELTIER, HIGH);  // HIGH = Apagado (Relé NA)
        }
        else {
            // Modo Enfriamiento: Prende Peltier, Apaga Lámpara
            digitalWrite(PIN_PELTIER, LOW);   // LOW = Encendido (Relé NA)
            digitalWrite(PIN_LAMPARA, HIGH);  // HIGH = Apagado (Relé NA)
        }
    }

    // Actualizar Pantalla LCD
    lcd.clear();

    if (temperatura == DEVICE_DISCONNECTED_C) {
        lcd.setCursor(0, 0);
        lcd.print("Error Sensor");
        lcd.setCursor(0, 1);
        lcd.print("DS18B20 Descon.");
    }
    else {
        // Línea 1: Temperatura y estado del ciclo en curso
        lcd.setCursor(0, 0);
        lcd.print("T:");
        lcd.print(temperatura, 1);
        lcd.print((char)223);
        lcd.print("C ");

        if (estadoCiclo == 0) lcd.print("CALOR");
        else lcd.print("FRIO");

        // Línea 2: Visualización de los umbrales
        lcd.setCursor(0, 1);
        lcd.print("LL:");
        lcd.print(tempLL, 1);
        lcd.print(" ");
        lcd.print("HL:");
        lcd.print(tempHL, 1);
    }

    delay(300);
}