
#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal.h>
#include <Keypad.h>

// -------------------------
// SENSOR DS18B20
// -------------------------
#define DS18B20_PIN 4

OneWire oneWire(DS18B20_PIN);
DallasTemperature sensors(&oneWire);

// -------------------------
// LCD 16x2
// -------------------------
LiquidCrystal lcd(13, 14, 27, 26, 25, 33);

// -------------------------
// TECLADO 4x4
// SOLO PRIMERAS 3 FILAS
// -------------------------
const byte FILAS = 4;
const byte COLUMNAS = 4;

char teclas[FILAS][COLUMNAS] = {
  {'C', 'D', 'B', 'A'},
  {'9', '#', '6', '3'},
  {'8', '0', '5', '2'},
  {'7', '*', '4', '1'}
};

byte pinesFilas[FILAS] = {15, 21, 18, 22};
byte pinesColumnas[COLUMNAS] = {16, 2, 17, 32};

Keypad teclado = Keypad(
  makeKeymap(teclas),
  pinesFilas,
  pinesColumnas,
  FILAS,
  COLUMNAS
);

// -------------------------
// RELEVADORES
// -------------------------
#define RELE_PELTIER 19
#define RELE_LAMPARA 23

#define ENCENDIDO LOW
#define APAGADO HIGH

// -------------------------
// TEMPERATURAS
// -------------------------
float tempMin = 22.0;
float tempMax = 28.0;
float temperatura = 0.0;

bool enfriando = false;

// -------------------------
// CONFIGURACIÓN
// -------------------------
// A = Guardar
// B = Temperatura mínima
// C = Temperatura máxima

char modo = 'A';
String entrada = "";

// -------------------------
// TEMPORIZADORES
// -------------------------
unsigned long tiempoSensor = 0;
unsigned long tiempoLCD = 0;

// -------------------------
// MOSTRAR TEXTO EN LCD
// -------------------------
void mostrarLinea(byte fila, String texto) {
  lcd.setCursor(0, fila);
  lcd.print("                ");
  lcd.setCursor(0, fila);
  lcd.print(texto.substring(0, 16));
}

// -------------------------
// CONVERTIR ENTRADA
// -------------------------
float convertirTemperatura(String numero) {

  long valor = numero.toInt();

  float resultado;

  if (numero.length() >= 3) {

    resultado = valor / 100.0;

  } else {

    resultado = valor;
  }

  // Redondeo especial:
  // 19.99 -> 20.0
  // 20.99 -> 21.0

  if (numero.length() >= 3 && valor % 100 == 99) {

    resultado = (float)(valor / 100 + 1);
  }

  return resultado;
}

// -------------------------
// CONTROL AUTOMÁTICO
// -------------------------
void controlarTemperatura() {

  if (temperatura >= tempMax) {
    enfriando = true;
  }

  if (temperatura <= tempMin) {
    enfriando = false;
  }

  if (enfriando) {

    digitalWrite(RELE_PELTIER, ENCENDIDO);
    digitalWrite(RELE_LAMPARA, APAGADO);

  } else {

    digitalWrite(RELE_PELTIER, APAGADO);
    digitalWrite(RELE_LAMPARA, ENCENDIDO);
  }
}

// -------------------------
// ACTUALIZAR LCD
// -------------------------
void actualizarLCD() {

  if (modo == 'B') {

    mostrarLinea(0, "Config. MINIMA");
    mostrarLinea(1, "Entrada: " + entrada);

  }

  else if (modo == 'C') {

    mostrarLinea(0, "Config. MAXIMA");
    mostrarLinea(1, "Entrada: " + entrada);

  }

  else {

    mostrarLinea(0, "Temp: " + String(temperatura, 1) + " C");

    mostrarLinea(1, "Min:" + String(tempMin, 1) +
                    " Max:" + String(tempMax, 1));
  }
}

// -------------------------
// PROCESAR TECLADO
// -------------------------
void procesarTeclado() {

  char tecla = teclado.getKey();

  if (tecla == NO_KEY) {
    return;
  }

  // MOSTRAR SOLAMENTE LA TECLA
  // EN EL MONITOR SERIAL
  Serial.println(tecla);

  // B = CONFIGURAR MÍNIMA
  if (tecla == 'B') {

    modo = 'B';
    entrada = "";
    return;
  }

  // C = CONFIGURAR MÁXIMA
  if (tecla == 'C') {

    modo = 'C';
    entrada = "";
    return;
  }

  // A = GUARDAR
  if (tecla == 'A') {

    if (modo != 'B' && modo != 'C') {
      return;
    }

    if (entrada.length() == 0) {
      return;
    }

    float nuevoValor = convertirTemperatura(entrada);

    // GUARDAR MÍNIMA
    if (modo == 'B') {

      if (nuevoValor > 0 && nuevoValor < tempMax) {

        tempMin = nuevoValor;

        modo = 'A';
        entrada = "";

      } else {

        mostrarLinea(0, "Valor incorrecto");
        mostrarLinea(1, "Min debe < Max");

        delay(1200);
        entrada = "";
      }
    }

    // GUARDAR MÁXIMA
    else if (modo == 'C') {

      if (nuevoValor > tempMin && nuevoValor <= 99) {

        tempMax = nuevoValor;

        modo = 'A';
        entrada = "";

      } else {

        mostrarLinea(0, "Valor incorrecto");
        mostrarLinea(1, "Max debe > Min");

        delay(1200);
        entrada = "";
      }
    }

    return;
  }

  // SOLO PERMITIR NÚMEROS
  if (tecla >= '0' && tecla <= '9') {

    // SI ESCRIBE 88, BORRAR
    if (entrada == "8" && tecla == '8') {

      entrada = "";
      return;
    }

    // MÁXIMO 6 DÍGITOS
    if (entrada.length() < 6) {

      entrada += tecla;
    }
  }
}

// -------------------------
// SETUP
// -------------------------
void setup() {

  Serial.begin(115200);

  sensors.begin();

  lcd.begin(16, 2);

  pinMode(RELE_PELTIER, OUTPUT);
  pinMode(RELE_LAMPARA, OUTPUT);

  digitalWrite(RELE_PELTIER, APAGADO);
  digitalWrite(RELE_LAMPARA, APAGADO);

  lcd.clear();

  mostrarLinea(0, "Control de temp.");
  mostrarLinea(1, "Iniciando...");

  delay(1500);

  sensors.requestTemperatures();

  temperatura = sensors.getTempCByIndex(0);
}

// -------------------------
// LOOP
// -------------------------
void loop() {

  procesarTeclado();

  // LEER SENSOR CADA SEGUNDO
  if (millis() - tiempoSensor >= 1000) {

    tiempoSensor = millis();

    sensors.requestTemperatures();

    float nuevaTemperatura = sensors.getTempCByIndex(0);

    if (nuevaTemperatura != DEVICE_DISCONNECTED_C) {

      temperatura = nuevaTemperatura;

      if (modo == 'A') {

        controlarTemperatura();
      }
    }
  }

  // ACTUALIZAR LCD
  if (millis() - tiempoLCD >= 300) {

    tiempoLCD = millis();

    actualizarLCD();
  }
}
