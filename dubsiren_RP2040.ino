#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/clocks.h"
#include "math.h"
#include "LittleFS.h"
#include "Bounce2.h"
#include "ArduinoJson.h"
#include "Wire.h"
#include "GyverOLED.h"

// OLED Display
GyverOLED<SSD1306_128x64, OLED_BUFFER> oled;

// #define LONG_PRESS_DURATION 3000

// Version
#define VER "1.2.3"
const byte LOGLEVEL = 1;

// Definition der IO's
// 74HC4051: Ausgang an ADC0, Adresse an GPIO2..4
const int muxAdcPin = A0;
const int muxPinA = 2;
const int muxPinB = 3;
const int muxPinC = 4;
// Kanäle am MUX (X0..X7)
const int freqPotPin       = 0;  // Tune
const int lfoFreqPotPin    = 1;  // LFO Frequenz
const int lfoAmpPotPin     = 2;  // LFO Amount
const int envTimePotPin    = 3;  // Poti 4: Dauer der Hüllkurve
const int envAmpPotPin     = 4;  // Poti 5: Stärke der Hüllkurve
const int echoTimePotPin   = 5;  // Poti 6: Delaytime
const int echoFbPotPin     = 6;  // Poti 7: Feedback
const int echoLevelPotPin  = 7;  // Poti 8: Echo-Anteil

const int wave_outputPin = 5; // Pin, an dem der Rechteckton ausgegeben wird

const int shiftPin1 = 6;  // shift-Button : Envelope / Bank Select (during hold)
const int shiftPin2 = 7;  // SAVE Button
const int selectWaveFormPin = 8; // WaveForm Select Button
const int selectLFOPin = 9;  // Togglebutton LFO Source / Toggle Special Flags (during hold)

const int firePin1 = 18;  // Steuerpin für die Tonaktivierung1
const int firePin2 = 19;  // Steuerpin für die Tonaktivierung2
const int firePin3 = 20;  // Steuerpin für die Tonaktivierung3
const int firePin4 = 21;  // Steuerpin für die Tonaktivierung4

// LED 
const int LEDLfo1 = 17; 
const int LEDLfo2 = 16;
const int LEDShift1 = 14;
const int LEDSave = 15;

const int LEDFire1 = 10;
const int LEDFire2 = 11;
const int LEDFire3 = 12;
const int LEDFire4 = 13;



// Variablen/Konstanten for display
unsigned long previousMillisDisplay = 0;  

// Bounce Objekte erstellen zur Tastenabfrage
Bounce fire1;
Bounce fire2;
Bounce fire3;
Bounce fire4;
Bounce selectLFO;
Bounce shift1;
Bounce shift2;
Bounce selectWaveForm;


byte actualFireButton = 0;
byte actualFireButtonBak = 0;
byte lastFireButtonPressed = 0;

// 4 Bänke * 4 FireButtons = 16 Speicherplätze;
volatile byte bank = 1;
byte bankBak = 1;

volatile byte activeSlot = 1;      // Speicherplatz (1..16), dessen Daten gerade geladen sind

// wenn die Firebutton lange gedrückt sind
bool longPressDetected = false;

// globale V. für Schalter für WaveForm, wo der Wert reinwandert, egal ob per Taster oder Kippschalter
byte valLfoWaveformSwitch = 0;


// Konstanten für den minimalen und maximalen Wert der blanken Frequenz ohne Modulation
const float minVal = 35;
const float maxVal = 8000;
// minimaler und maximaler Wert der Frequenz nach der LFO-Modulation
const float minValMod = 20;
const float maxValMod = 16000;

// Variablen
int zaehler = 0;     

// Parameter Pitch/Tune
int baseFrequency = 1000;

// Parameter LFO:
float lfo1Frequency = 5;  // LFO1-Frequenz in Hz (0.5 Hz = 2 Sekunden Periode)
float lfo1Amplitude = 0;

// Parameter LFO2:
float lfo2Frequency = 5;  // LFO2-Frequenz in Hz 
float lfo2Amplitude = 0;

// Parameter ENVELOPE-Generator:
float envelopeDuration = 1;  
float envelopeAmplitude = 0;

float duty = 50;

// die aktuellen Werte für Envelope und LFO
float envelope = 1;
float lfo1ValueActual = 1;
float lfo2ValueActual = 1;

// die finale LFO WaveForm Variable, die durch Schalter oder Speicher gesetzt wird
enum eLfoWaveform { SQUARE, TRIANGLE, SAWTOOTH };
eLfoWaveform lfo1Waveform = TRIANGLE;  //
eLfoWaveform lfo2Waveform = SQUARE;  //
volatile uint8_t outWaveform = SQUARE; // Oszillator: SQUARE, TRIANGLE, SAWTOOTH

bool dataSaved = false;

// globale Variablen, die der LFO und envelope zurückgibt

float lfo1Value = 0;
float lfo2Value = 0;
float envelopeValue = 1;
int lfo1Direction = 1;  // Richtung des LFO: 1 aufwärts, -1 abwärts
int lfo2Direction = 1;  // Richtung des LFO: 1 aufwärts, -1 abwärts

unsigned long previousMillisLFO1 = 0;
unsigned long previousMillisLFO2 = 0;
unsigned long previousMillisEnv = 0;
unsigned long previousMillisLED = 0;
// volatile unsigned long previousMillisLEDPoll = 0;

float lfovalue_finalLFO1 = 0;
float lfovalue_finalLFO2 = 0;


// Wenn Ton abgefeuert werden soll (coreübergreifend):
volatile bool runSound = 1;
volatile float liveLfo1Phase = 0;  // Phase von LFO1 seit dem Tonstart, in Perioden (1.0 = eine volle Periode)
volatile float liveModFreq = 0;    // aktuelle Tonfrequenz in Hz (-100 = Ton aus)

// shiftToggle-taste
byte lfoToggleState = 0;   // 0 = LFO1, 1 = LFO2, 2 = Oszillator

// shiftState: Byte, in dem eine Kombination aus Shift1 und Shift2 gespeichert wird, 
// coreübergreifend
volatile byte shiftState = 0;

// zeitliche Verzögerung der Shift1-Taste für BankSelect - ShiftMode
unsigned long shift1PressStart = 0;
bool shift1BankSelectActive = false;

// zeitliche Verzögerung der LFO-Taste – Spezial-Flags
unsigned long selectLFOoptionFlagsPressStart = 0;
bool selectLFOoptionFlagsActive = false;

// Modulationsselektor: 0:LFO1, 1: LFO2, 2:Envelope
// wird gesetzt bei pos. Flange LFO1 oder LFO2 oder neg.Flange Shift1
byte modSelect = 0; 


bool blinkState = 0;
bool blinkState_slow = 0;
byte blinkCounter1 = 0;

// LEDs Firebutton 1 aus 4 mit Status an oder aus
byte selectedFireLed = 0;
bool selectedFireLedState = 0;

// Diese Variable merkt sich die zuletzt im Save-Modus ausgewählte Taste. 
// 0 bedeutet: noch keine Taste ausgewählt.
// brauchen wir für die Display-Darstellung in den Bank Select und Save-Screen
volatile byte shiftSelectedFireButton = 0;

// LED1+2

int pwm_led = 1000;

/////////// Definition der Werte, die von den 3 Potis gelesen werden
int valPotiPitch = 0;
int valPotiFreqLFO = 0;
int valPotiAmpLFO = 0;

// temporäre Sicherung der Werte der Potis zum Vergleich, obs gewackelt hat
int valPotiPitchBak = 0;
int valPotiFreqLFOBak = 0;
int valPotiAmpLFOBak = 0;

//  Flags zum ein/Ausschalten von diversen Optionen

byte optionFlags = 0b0000000;  // binär x,x,x,x,x,x,x,Retrigger LFO2
// 0b00000001 : Restart LFO2 on Firepress
// 0b00000010 : Synchronize LFO1 + LFO2
// 0b00000100 : LFO1 Factor Double Amp

// wie viel Prozent darf sich das Poti ändern, bis ein wert als geändert gilt?
const int potiTolerance = 10;

// Flags, ob sich ein Wert geändert hat
bool potiPitchChanged = false;
bool potiFreqLFOChanged = false;
bool potiAmpLFOChanged = false;

// Letzte Werte ausschließlich für die OLED-Bewegungserkennung
int oledPotiPitchBak = 0;
int oledPotiFreqLFOBak = 0;
int oledPotiAmpLFOBak = 0;

// Display-Konstanten und variablen
const unsigned long OLED_UPDATE_INTERVAL = 50;   // Mindestabstand zwischen zwei Redraws
const unsigned long OLED_SETTLE_DELAY    = 200;  // Nachlauf nach der letzten Potibewegung

// volatile, weil CORE0 und CORE1 auf diese Variablen zugreifen dürfen
volatile bool coreReady = false;        // Core 0 meldet: setup() ist fertig
// Display-Refresh notwendig
volatile bool displayDirty = true;               // true = beim Start einmal zeichnen

volatile unsigned long displaySettleTime = 0;    // Zeitpunkt für den "Nachlauf"-Refresh

// Kurze Vollbild-Anzeige nach einer Wellenformwahl
const unsigned long WAVE_OVERLAY_MS = 1500;
volatile bool waveOverlayActive = false;
volatile bool waveOverlayDirty  = false;
volatile unsigned long waveOverlayStart = 0;
volatile byte waveOverlaySource = 0;   // 0 = LFO1, 1 = LFO2, 2 = Oszillator
volatile byte waveOverlayWave   = 0;   // SQUARE, TRIANGLE, SAWTOOTH


volatile unsigned long lastPotMoveTime = 0;   // Zeitpunkt der letzten Potibewegung (für den Zoom)
volatile bool envViewActive = false;   // Hüllkurven-Ansicht nach Bewegen von Poti 4/5

bool lfo1WaveformChanged = false;

String receiveStr = ""; // Hier wird die empfangene Zeichenkette gespeichert
bool receiveStrComplete = false;

// für die save-Anzeige
volatile bool saveConfirmation = false;
volatile bool saveSucceeded = false;
volatile byte savedFireNumber = 0;

/////////////////////////////////////////////////////////////////////////////////////////////////////
// Beispiel

// 18:00:44.574 -> read file fire1.json: {"pitch":761,"lfoFreq":9.544205,"lfoAmount":97,"lfo2Freq":9.209431,"lfo2Amount":100,"waveform":2,"waveform2":1,"dutyCycle":50}

// 18:00:44.574 -> read file fire2.json: {"pitch":786,"lfoFreq":25.25,"lfoAmount":49,"lfo2Freq":3.247249,"lfo2Amount":0,"waveform":0,"waveform2":0,"dutyCycle":50}

// 18:00:44.574 -> read file fire3.json: {"pitch":968,"lfoFreq":18.19941,"lfoAmount":32,"lfo2Freq":0.197741,"lfo2Amount":100,"waveform":1,"waveform2":1,"dutyCycle":8}

// 18:00:44.574 -> read file fire4.json: {"pitch":1124,"lfoFreq":7.647839,"lfoAmount":34,"lfo2Freq":4.8111,"lfo2Amount":4,"waveform":0,"waveform2":1,"dutyCycle":50}


/////////////////////////////////////////////////////////////////////////////////////////////////////

// Prototypen von Funktionen, falls der Kompiler keine Prototyp erzeugt
void drawOLEDWaveform();
void drawWaveOverlay();
void drawBottomBar();
void drawLfoPreview(int left, int right, int top, int bottom, bool withEnv);
void drawFreqBar(int xLeft, int xRight, int yTop, int yBottom);
void drawBankSelectScreen();
void drawSaveScreen();
void drawFireSlotBoxes(byte selectedButton);
void drawResetScreen();
void drawLFOOptionsScreen();

////////////////////////////////////////////////////////////////////////////////

void setDefaultDataSet(){
  baseFrequency     = 1000;
  lfo1Frequency     = 15;
  lfo1Amplitude     = 0.0;
  lfo2Frequency     = 5.0;
  lfo2Amplitude     = 0.0;
  envelopeDuration  = 2;
  envelopeAmplitude = 0;
  lfo1Waveform      = TRIANGLE;
  lfo2Waveform      = SQUARE;
  outWaveform       = SQUARE;
  duty = 50;
}


// Werte von den Potis und Schaltern in eine JSON datei speicher
String values2JSON(){
  // Erstelle einen JSON-Dokument Puffer mit genügend Speicher
  // StaticJsonDocument<200> dataSet;
   JsonDocument dataSet;

  // Plain
  dataSet["pitch"]     = baseFrequency;
  dataSet["lfoFreq"]   = lfo1Frequency;
  dataSet["lfoAmount"] = lfo1Amplitude;
  dataSet["lfo2Freq"]   = lfo2Frequency;
  dataSet["lfo2Amount"] = lfo2Amplitude;
  dataSet["envTime"]   = envelopeDuration;
  dataSet["envAmount"] = envelopeAmplitude;
  dataSet["waveform"]  = lfo1Waveform;
  dataSet["waveform2"]  = lfo2Waveform;
  dataSet["dutyCycle"]  = duty;
  dataSet["oscWave"]  = (int)outWaveform;
  dataSet["optionFlags"]  = optionFlags;

  // Erstelle einen JSON-String
  String jsonString;
  serializeJson(dataSet, jsonString);

  // JSON-String ausgeben
  return jsonString;
}

void JSON2values(String jsonString) {
  // Erstelle ein JSON-Dokument für das Parsen
  // StaticJsonDocument<200> dataSet;
  JsonDocument dataSet;

  // Deserialisiere den JSON-String
  DeserializationError error = deserializeJson(dataSet, jsonString);

  // Überprüfen, ob die Deserialisierung erfolgreich war
  if (error) {
    Serial.print("Fehler beim Parsen: ");
    Serial.println(error.f_str());
    return;
  }

  baseFrequency = dataSet["pitch"];
  lfo1Frequency = dataSet["lfoFreq"];
  lfo1Amplitude = dataSet["lfoAmount"];
  lfo2Frequency = dataSet["lfo2Freq"];
  lfo2Amplitude = dataSet["lfo2Amount"];
  envelopeDuration = dataSet["envTime"];
  envelopeAmplitude = dataSet["envAmount"];
  lfo1Waveform = dataSet["waveform"];
  lfo2Waveform = dataSet["waveform2"];
  duty = dataSet["dutyCycle"];
  outWaveform = dataSet["oscWave"] | 0;   // alte Presets: Rechteck
  optionFlags = dataSet["optionFlags"];
}

String readSettings(String configFile){
    // Daten lesen
    String value;
    File file = LittleFS.open(configFile, "r");
    if (file) {
        value = file.readStringUntil('\n');
        //Serial.println("read file "+configFile+": "+value);
        file.close();
    } else {
        //Serial.println("Error during reading of file "+configFile);
        setDefaultDataSet();
        String _json = values2JSON();
        dataSaved = writeSettings(_json,configFile);
    }
  return(value);
}

bool writeSettings(String _json, String configFile){
  // Daten schreiben
  File file = LittleFS.open(configFile, "w");
  if (file) {
      // String in die Datei schreiben
      file.println(_json);  // Schreibt den String und fügt einen Zeilenumbruch hinzu
      file.close();
      return(true);
  } else {
    return(false);
  }
}

bool deleteSettings(String configFile){
 // Datei löschen
  if (LittleFS.remove(configFile)) {
    Serial.println("Datei erfolgreich gelöscht.");
    return true;
  } else {
    Serial.println("Datei konnte nicht gelöscht werden!");
    return false;
  }

}

void debug(String s){
  if (LOGLEVEL > 0){
    Serial.println(s);
  }
}

// Serielle Ausgabe eines Float oder int, mit mehr Zeichen als die Standardmethode
void debugFloat(float f){
  if (LOGLEVEL > 0){
    char buffer[10];  // Puffer für die Zeichenkette, stelle sicher, dass er groß genug ist
    dtostrf(f, 6, 4, buffer);  // 6 Zeichen insgesamt, 4 Dezimalstellen
    String myString = String(buffer);
    Serial.println(myString);
  }
}



// Funktion zur Umwandlung einer linearen Eingangsgröße in eine logarithmische Ausgabe
float linearToLogarithmic(float value,float min, float max) {
  
  float percentage = (value - min ) / ((max - min)/100);
  // Überprüfen, ob die Eingabewerte sinnvoll sind
  if (percentage < 0.0) percentage = 0.0;
  if (percentage > 100.0) percentage = 100.0;

  //int rasterpercentage = percentage ;
  
  // Skaliere den Prozentwert auf den Bereich [0, 1]
  float scaledPercentage = percentage / 100.0;

  // Berechne die logarithmische Ausgabe
  // logarithmischer Bereich mit Basis 10
  float logMin = log10(min);
  float logMax = log10(max);
  
  // Interpolieren im logarithmischen Raum
  float logValue = logMin + scaledPercentage * (logMax - logMin);
  
  // Rückkonvertieren in den linearen Raum
  float outputValue = pow(10, logValue);
  //debug(String(value)+';'+String(percentage)+';'+String(outputValue));
  return outputValue;
}

// Generators
float calculateEnvelope(float envelopeDuration, float envelopeAmplitude) {

  unsigned long currentMillis = millis();

  // Tatsächlich vergangene Zeit
  float elapsedMillis = currentMillis - previousMillisEnv;
  previousMillisEnv = currentMillis;

  // Geschwindigkeit des Envelope
  float schrittweite_envelope =
    envelopeDuration * elapsedMillis / 5000.0;


  // Envelope-Wert verringern
  envelopeValue -= schrittweite_envelope;

  if (envelopeValue <= 0.0) {
    envelopeValue = 0.0;
  }


  float envelopeValueLog =
    linearToLogarithmic(envelopeValue, 0.0, 1.0);

  float envelope =
    ((envelopeValue - 0.5) * 1.9) *
    (envelopeAmplitude / 100) + 1;

  return envelope;
}


float calculateLFOWave1(float lfoFrequency, float amplitude) {

  unsigned long currentMillis = millis();

  // Tatsächlich vergangene Zeit seit dem letzten LFO-Update
  float elapsedMillis = currentMillis - previousMillisLFO1;
  previousMillisLFO1 = currentMillis;

  // LFO-Schritt entsprechend der tatsächlich vergangenen Zeit
  float schrittweite = lfoFrequency * elapsedMillis / 1000.0;
  // Dreieck, Rechteck und Sägezahn: pro Schritt eine halbe Periode
  liveLfo1Phase += schrittweite / 2.0;   

  switch (lfo1Waveform) {

    case SQUARE:
      // LFO intern als Dreieck laufen lassen
      lfo1Value += schrittweite * lfo1Direction;

      // Auch bei größeren Zeitsprüngen korrekt über die Grenzen gehen
     while (lfo1Value > 1.0 || lfo1Value < 0.0) {
      if (lfo1Value > 1.0) {
        lfo1Value = 2.0 - lfo1Value;
        lfo1Direction = -1;
      }

      if (lfo1Value < 0.0) {
        lfo1Value = -lfo1Value;
        lfo1Direction = 1;
      }
    }
      
      if(amplitude == -100){
        lfovalue_finalLFO1 = (lfo1Value <= 0.5) ? 0.5 : -100; // -100 = muting

      } else {

        if(amplitude < 0){

          // 3-er Raster
          if(lfo1Value < 0.25){
            lfovalue_finalLFO1 = 0;
          }else if(lfo1Value < 0.75){
            lfovalue_finalLFO1 = 0.5;
          }else {
            lfovalue_finalLFO1 = 1;
          }

        }else{
          lfovalue_finalLFO1 = (lfo1Value >= 0.5) ? 1 : 0;
        }
      }

      break;
    case TRIANGLE:

      lfo1Value += schrittweite * lfo1Direction;

      // Auch bei größeren Zeitsprüngen korrekt über die Grenzen gehen

      while (lfo1Value > 1.0 || lfo1Value < 0.0) {
          if (lfo1Value > 1.0) {
              lfo1Value = 2.0 - lfo1Value;
              lfo1Direction = -1;
              //lfo1PeriodenCounter++;
          }

          if (lfo1Value < 0.0) {
              lfo1Value = -lfo1Value;
              lfo1Direction = 1;
              //lfo1PeriodenCounter++;
          }
      }

      lfovalue_finalLFO1 = lfo1Value;
      break;

    case SAWTOOTH:

      lfo1Value -= schrittweite / 2;

      // Auch bei größeren Zeitsprüngen korrekt über den Anfang springen
      while (lfo1Value <= 0) {
        lfo1Value += 1.0;
      }

      lfovalue_finalLFO1 = lfo1Value;

      break;
  }


  // lfovalue_finalLFO1 liegt zwischen 0..1:
  // Verschieben der Mitte auf den Nullpunkt
  // Skalierung mit der LFO-Amplitude
  // Verschieben des Nullpunktes auf 1:
  // Ergebnis kann als Frequenz-Multiplikator verwendet werden

  float lfovalue_final1 = 0;

  if(lfovalue_finalLFO1 == -100){

    // negativ für Sonderfunktionen wie Muting
    lfovalue_final1 = lfovalue_finalLFO1;

  }else{

    lfovalue_final1 =
      ( ((lfovalue_finalLFO1 - 0.5) * 1.5) *
        ((amplitude / 100) *
        (optionFlags & 0b00000100 ? 2 : 1))
      ) + 1.0;
  }

  return(lfovalue_final1);
}

float calculateLFOWave2(float frequency, float amplitude) {

  unsigned long currentMillis = millis();

  // Tatsächlich vergangene Zeit seit dem letzten LFO-Update
  float elapsedMillis = currentMillis - previousMillisLFO2;
  previousMillisLFO2 = currentMillis;

  // LFO-Schritt entsprechend der tatsächlich vergangenen Zeit
  float schrittweite = frequency * elapsedMillis / 1000.0;


  switch (lfo2Waveform) {

    case SQUARE:

      lfo2Value += schrittweite * lfo2Direction;

      // Grenzüberschreitung korrigieren
      while (lfo2Value > 1.0 || lfo2Value < 0.0) {
        if (lfo2Value > 1.0) {
          lfo2Value = 2.0 - lfo2Value;
          lfo2Direction = -1;
        }

        if (lfo2Value < 0.0) {
          lfo2Value = -lfo2Value;
          lfo2Direction = 1;
        }
      }

      lfovalue_finalLFO2 = (lfo2Value >= 0.5) ? 1 : 0;
      break;

    case TRIANGLE:

      lfo2Value += schrittweite * lfo2Direction;

      // Grenzüberschreitung korrigieren
      while (lfo2Value > 1.0 || lfo2Value < 0.0) {
        if (lfo2Value > 1.0) {
          lfo2Value = 2.0 - lfo2Value;
          lfo2Direction = -1;
        }

        if (lfo2Value < 0.0) {
          lfo2Value = -lfo2Value;
          lfo2Direction = 1;
        }
      }

      lfovalue_finalLFO2 = lfo2Value;

      break;


    case SAWTOOTH:

      lfo2Value -= schrittweite / 2;

      while (lfo2Value <= 0) {
        lfo2Value += 1.0;
      }

      lfovalue_finalLFO2 = lfo2Value;

      break;
  }


  // LFO-Wert auf Frequenzmultiplikator umrechnen

  float lfovalue_final1 =
    (((lfovalue_finalLFO2 - 0.5) * 1.5) *
     (amplitude / 100)) + 1.0;

  return(lfovalue_final1);
}

// LFO2-Frequenz: bei Flag 2 auf das nächste ganzzahlige Vielfache von LFO1 einrasten
// float getLfo2Frequency() {
//   if (!(optionFlags & 0b00000010)) return lfo2Frequency;   // Flag aus: freie Frequenz
//   if (lfo1Frequency <= 0.0) return lfo2Frequency;          // Schutz gegen Division durch 0

//   float n = roundf(lfo2Frequency / lfo1Frequency);         // nächstes Vielfaches
//   if (n < 1.0) n = 1.0;                                    // mindestens 1x LFO1
//   return n * lfo1Frequency;
// }

// LFO2-Frequenz, bei Flag 2 auf ein ganzzahliges Vielfaches von LFO1 eingerastet (mit übergebenen Werten)
float syncedLfo2Frequency(float f1, float f2, byte flags) {
  if (!(flags & 0b00000010)) return f2;
  if (f1 <= 0.0) return f2;
  float n = roundf(f2 / f1);
  if (n < 1.0) n = 1.0;
  return n * f1;
}

float getLfo2Frequency() {
  return syncedLfo2Frequency(lfo1Frequency, lfo2Frequency, optionFlags);
}

float mapFloat(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// ---------- PWM-Audio-Generator (DMA + PolyBLEP) ----------
const uint16_t AUDIO_WRAP = 1023;          // 10 Bit
const int AUDIO_N = 256;                   // Samples pro Puffer (ca. 2 ms)

volatile uint32_t phaseInc   = 0;
volatile uint32_t pulseWidth = 0x80000000u;  // 50 %
volatile int32_t  gateTarget = 0;    // 0 = aus, 512 = an

// Ausrichtung auf 1024 Byte, damit die DMA im Ring lesen kann
static uint32_t audioBuf[2][AUDIO_N] __attribute__((aligned(1024)));
int dmaCh[2];
uint audioSlice, shift;
float sampleRate;

// ---------- Echo (Testwerte fest eingestellt) ----------
const uint32_t ECHO_RATE     = 18000;   // Ziel-Abtastrate des Echos in Hz
const uint32_t ECHO_MIN_MS   = 30;      // Poti links
const uint32_t ECHO_MAX_MS   = 1300;    // Poti rechts (Puffer reicht bis ca. 3500)
volatile int32_t echoFeedback = 0;      // 0..256 (256 = 100 %)
volatile int32_t echoLevel    = 0;      // 0..256 (256 = 100 %)

const int32_t  ECHO_FILTER   = 64;     // Bandpass: 0 = aus, 256 = stark
const int32_t  ECHO_GLIDE_SHORTER = 1024;  // max. Tempo beim Verkürzen (256 = 1 Sample pro Sample)
const int32_t  ECHO_GLIDE_LONGER  = 192;   // beim Verlängern, unter 256 bleiben (sonst rückwärts)
const uint32_t ECHO_SIZE = 65536;       // Samples = 128 KB RAM, Zweierpotenz!
static int16_t echoBuf[ECHO_SIZE];
int32_t  echoDiv   = 7;                 // jedes wievielte Sample, wird in initAudio berechnet
volatile uint32_t echoDelay = 2;        // Ziel-Delaytime in Echo-Samples

// bekommt das trockene Sample (-512..511), liefert das Echo dazu
static __force_inline int32_t echoProcess(int32_t dry) {
  static uint32_t wp = 0;
  static int32_t acc = 0, cnt = 0, lp = 0, hp = 0, bp = 0;

  acc += dry;
  if (++cnt >= echoDiv) {               // neues Echo-Sample
    int32_t in = (acc * 16) / cnt;      // Mittelwert, 4 Bit mehr für saubere Ausklänge
    static int32_t cur = 0;             // aktuelle Delaytime * 256
    int32_t target = echoDelay << 8;
    if (cur == 0) cur = target;
    cur += constrain((target - cur) >> 10, -ECHO_GLIDE_SHORTER, ECHO_GLIDE_LONGER);  // -> Pitch-Effekt

    uint32_t r = wp - (cur >> 8);
    int32_t a = echoBuf[r & (ECHO_SIZE - 1)];
    int32_t b = echoBuf[(r - 1) & (ECHO_SIZE - 1)];
    int32_t e = a + (((b - a) * (cur & 255)) >> 8);      // zwischen zwei Samples
    // Bandpass, wirkt bei jeder Wiederholung erneut
    const int32_t lpK = 256 - ((156 * ECHO_FILTER) >> 8);   // Tiefpass: Höhen weg
    const int32_t hpK = 2 + ((30 * ECHO_FILTER) >> 8);      // Hochpass: Bässe weg
    lp += ((e - lp) * lpK) >> 8;
    hp += (lp - (hp >> 8)) * hpK;       // mit 8 Bit mehr Genauigkeit
    bp = lp - (hp >> 8);
    int32_t v = in + ((bp * echoFeedback) >> 8);
    echoBuf[wp & (ECHO_SIZE - 1)] = constrain(v, -8192, 8191);
    wp++;
    acc = 0;
    cnt = 0;
  }
  return ((bp >> 4) * echoLevel) >> 8;
}

// glättet einen Sprung bei Phase 0, Ergebnis -256..256
static __force_inline int32_t polyBlep(uint32_t t, uint32_t inc) {
  uint32_t d = inc >> 8;
  if (d == 0) return 0;
  if (t < inc) {                     // kurz nach dem Sprung
    int32_t r = 256 - min((int32_t)(t / d), (int32_t)256);
    return -((r * r) >> 8);
  }
  if (t > 0u - inc) {                // kurz vor dem Sprung
    int32_t r = 256 - min((int32_t)((0u - t) / d), (int32_t)256);
    return (r * r) >> 8;
  }
  return 0;
}

void __not_in_flash_func(fillBuffer)(uint32_t *out) {
  static uint32_t phase = 0;
  static int32_t gain = 0;
  uint32_t inc = phaseInc, pw = pulseWidth;
  uint8_t w = outWaveform;

  for (int i = 0; i < AUDIO_N; i++) {
    phase += inc;
    int32_t p = phase >> 22;         // 0..1023
    int32_t s;

    if (w == 0) {
      s = (phase < pw) ? 511 : -512;
      s += 2 * polyBlep(phase, inc);
      s -= 2 * polyBlep(phase - pw, inc);
    } else if (w == 1) {
      s = (p < 512) ? p * 2 - 512 : 1535 - p * 2;
    } else {
      s = p - 512 - 2 * polyBlep(phase, inc);
    }
    s = constrain(s, -512, 511);

    if (gain < gateTarget)      gain++;
    else if (gain > gateTarget) gain--;

    int32_t dry = (s * gain) >> 9;
    // halber Pegel für Direktton und Echo-Eingang: Reserve für die Wiederholungen
    // int32_t mix = (dry >> 1) + echoProcess(dry >> 1);

    const int32_t ECHO_INPUT = 128;   // Pegel ins Echo, 256 = voll, 128 = wie bisher
    int32_t mix = (dry >> 1) + echoProcess((dry * ECHO_INPUT) >> 8);

    // weiche Begrenzung: Spitzen über 3/4 Pegel nur noch zu einem Viertel durchlassen
    if (mix > 384)       mix =  384 + ((mix - 384) >> 2);
    else if (mix < -384) mix = -384 + ((mix + 384) >> 2);
    mix = constrain(mix, -512, 511);

    out[i] = (uint32_t)(512 + mix) << shift;
  }
}

void __not_in_flash_func(onDma)() {
  for (int i = 0; i < 2; i++) {
    if (dma_channel_get_irq1_status(dmaCh[i])) {
      dma_channel_acknowledge_irq1(dmaCh[i]);
      fillBuffer(audioBuf[i]);
    }
  }
}

void initAudio() {
  gpio_set_function(wave_outputPin, GPIO_FUNC_PWM);
  audioSlice = pwm_gpio_to_slice_num(wave_outputPin);
  shift = pwm_gpio_to_channel(wave_outputPin) ? 16 : 0;
  sampleRate = (float)clock_get_hz(clk_sys) / (AUDIO_WRAP + 1);
  echoDiv   = (int32_t)(sampleRate / ECHO_RATE + 0.5f);

  pwm_set_clkdiv(audioSlice, 1.0f);
  pwm_set_wrap(audioSlice, AUDIO_WRAP);

  fillBuffer(audioBuf[0]);
  fillBuffer(audioBuf[1]);

  dmaCh[0] = dma_claim_unused_channel(true);
  dmaCh[1] = dma_claim_unused_channel(true);

  for (int i = 0; i < 2; i++) {
    dma_channel_config c = dma_channel_get_default_config(dmaCh[i]);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_ring(&c, false, 10);          // 2^10 = 1024 Byte
    channel_config_set_dreq(&c, pwm_get_dreq(audioSlice));
    channel_config_set_chain_to(&c, dmaCh[1 - i]);
    dma_channel_configure(dmaCh[i], &c, &pwm_hw->slice[audioSlice].cc, audioBuf[i], AUDIO_N, false);
    dma_channel_set_irq1_enabled(dmaCh[i], true);
  }

  irq_add_shared_handler(DMA_IRQ_1, onDma, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
  irq_set_enabled(DMA_IRQ_1, true);
  pwm_set_enabled(audioSlice, true);
  dma_channel_start(dmaCh[0]);
}

// Tonerzeugung
void playSound(float freqVal){
  if (runSound) dataSaved = false;

  if (runSound && freqVal != -100) {
    float f = constrain(freqVal, minValMod, maxValMod);
    phaseInc   = (uint32_t)(f / sampleRate * 4294967296.0f);
    pulseWidth = (uint32_t)(constrain(duty / 100.0f, 0.01f, 0.99f) * 4294967296.0f);
    gateTarget = 512;
  } else {
    gateTarget = 0;                           // weich ausblenden
  }
}






void setChangeState(bool p1, bool p2, bool p3, bool s1){
  potiPitchChanged = p1;
  potiFreqLFOChanged = p2;
  potiAmpLFOChanged = p3;
  lfo1WaveformChanged = s1;
  //debug("State Reset");
  requestDisplayUpdate();
}

bool chkLoop(int endCount){
  if(zaehler == endCount){
    zaehler = 0;
    return(true);
  }
  zaehler++;
  return(false);
}

// Setzt den LFO zurück, wenn in den Optionen definiert

void resetLFOParams(){
  unsigned long currentMillis = millis();
  lfo1Value = 0;
  lfo1Direction = 1;
 

  // Bit1: Sync LFO2
  if(optionFlags & 0b00000011){
    lfo2Value = 0;
    lfo2Direction = 1;
  }
  envelopeValue = 1;
  liveLfo1Phase = 0;
  
  //lfo2Direction = 1;
  // mit dem aktualisieren der millisekunden wird die Hüllkurve und LFO neu gestartet
  previousMillisLFO1 = currentMillis;
  previousMillisLFO2 = currentMillis;
  previousMillisEnv = currentMillis;
}

// void resetShiftState(){
//   dataSaved = true;
//   lfoToggleState = 0;
//   //shiftToggleState2 = 0;
//   modSelect = 0;
// }

void resetShiftState(){
  bool changed = (modSelect != 0 || lfoToggleState != 0);

  dataSaved = true;
  lfoToggleState = 0;
  modSelect = 0;

  if (changed) {
    setWaveFormSwitch();          // Wellenform-LEDs und -Schalter auf LFO1
    setChangeState(0,0,0,0);      // Poti-Übernahme zurücksetzen, löst auch den Display-Redraw aus
  }
}


byte combineBoolsToByte(bool b0, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7) {
  byte result = 0;
  
  result |= (b0 << 0);  // Bit 0
  result |= (b1 << 1);  // Bit 1
  result |= (b2 << 2);  // Bit 2
  result |= (b3 << 3);  // Bit 3
  result |= (b4 << 4);  // Bit 4
  result |= (b5 << 5);  // Bit 5
  result |= (b6 << 6);  // Bit 6
  result |= (b7 << 7);  // Bit 7
  
  return result;
}

// läd oder speichert einen Datensatz oder macht bei Shiftstate Spezialfunktionen
void loadOrSave(byte fireButton){
  // kein LFO-Taster gedrückt

  // Shifttaste 1 gedrückt : Bank wechseln, aber nicht sofort JSON laden
  if(shiftState == 1){ 
    shiftSelectedFireButton = fireButton;
    bank = fireButton; // Bank schreiben
    selectedFireLed = bank;
    //actualFireButton = 0;
    lastFireButtonPressed = 0;
    requestDisplayUpdate();  // OLED nach Bankwechsel aktualisieren
    resetShiftState();
  }
  else if(shiftState == 4){ // SelectLFO gehalten
    // Maskieren des jeweiligen Bytes (entspricht dem Fire-Button)
    uint8_t mask = 1 << fireButton -1; // weil es bei 0 losgeht und nicht bei 1
    // Bit toggeln mit XOR
    optionFlags ^= mask;
    dataSaved = true;          // LFO-Taste wurde als Modifier benutzt, kein LFO-Wechsel beim Loslassen
    requestDisplayUpdate();    // OLED nach optionsflagSelect aktualisieren
  }
  else{
    // virtuelle Taste ausrechnen 1..16
    byte buttonName = (bank * 4) - 4 + fireButton;
    // den Filename bestimmen
    String fileName = "fire"+String(buttonName)+".json";

    // LongPress: kein retriggern der LFO und Env., nur Ton Stoppen
    if(longPressDetected == 0){
      resetLFOParams();
    }
    // SAVE: Shifttaste 2 gedrückt : Werte speichern
    if(shiftState == 2){ 
      // Fire-Taste merken
      shiftSelectedFireButton = fireButton;

      // Tatsächlichen Speicherplatz merken (1-16)
      savedFireNumber = buttonName;

      // Daten speichern
      String _json = values2JSON();
      dataSaved = writeSettings(_json,fileName);

      if (dataSaved) activeSlot = buttonName;     // gespeichert: dieser Platz ist jetzt der aktive

      // Ergebnis für OLED bereitstellen
      saveSucceeded = dataSaved;
      saveConfirmation = true;

      // Display nach Bankwechsel aktualisieren
      requestDisplayUpdate();
    } else {
      
      // longPressDetected: wenn Ton gerade gehalten wird sollen die Werte nicht neu geladen werden bei drücken des selben Buttons
      if( ((fireButton != actualFireButtonBak) || (bankBak != bank)) && (longPressDetected == 0)){ 
        // load Values
        debug("Load");
        String _json = readSettings(fileName);
        JSON2values(_json);
        setChangeState(0,0,0,0);
        setWaveFormSwitch();
       
        // Merker, welcher Firebutton als letztes gedrückt wurde
        
        actualFireButtonBak = fireButton;
        activeSlot = buttonName; // übergeben ans Display, damit es die richtige Fire-Taste anzeigt
        //debug("actualFireButtonBak="+actualFireButtonBak);
        debug(_json);
      }
      bankBak = bank;
    }
  }
  return;
}

// Wahlschalter, welche WaveForm der LFO machen soll
void enumWaveForm(){
  
  valLfoWaveformSwitch++;
  if( (valLfoWaveformSwitch < 0)||(valLfoWaveformSwitch > 2)){
    valLfoWaveformSwitch = 0;
  }

  lfo1WaveformChanged = true;
}

// Stufe des selectLFO-Tasters -> modSelect (2 ist die Hüllkurve)
byte selectedModSelect(){
  return (lfoToggleState == 2) ? 3 : lfoToggleState;
}

void showWaveOverlay(){
  // im Shift-Modus wird LFO1 verstellt, außer in der Oszillator-Stufe
  if (modSelect == 2 && lfoToggleState == 2) return;
  waveOverlaySource = (modSelect == 3) ? 2 : (modSelect == 1) ? 1 : 0;
  waveOverlayWave   = valLfoWaveformSwitch;
  waveOverlayStart  = millis();
  waveOverlayDirty  = true;
  waveOverlayActive = true;
}

void updateFireKeys(){
  // steigende Flanke (Taster gedrückt)
  if (fire1.fell()){
    actualFireButton = 1;
    //firePressedTime = millis();  // Zeit des Tastendrucks speichern
    if(!fire2.read() || !fire3.read() ||!fire4.read()){
      longPressDetected = true;
    }else{
      // loadOrSave(actualFireButton,selectWaveformLFO);
      loadOrSave(actualFireButton);
      longPressDetected = false;     // Reset des Langdruck-Flags
    }
  }
  if (fire2.fell()){
    actualFireButton = 2;
    //firePressedTime = millis();  
    //longPressDetected = false;
    if(!fire1.read() || !fire3.read() ||!fire4.read()){
      longPressDetected = true;
    }else{
      // loadOrSave(actualFireButton,selectWaveformLFO);
      loadOrSave(actualFireButton);
      longPressDetected = false;     // Reset des Langdruck-Flags
    }
    
  }
  if (fire3.fell()){
    actualFireButton = 3;
    //firePressedTime = millis();  
    //longPressDetected = false;
    if(!fire1.read() || !fire2.read() ||!fire4.read()){
      longPressDetected = true;
    }else{
      loadOrSave(actualFireButton);
      longPressDetected = false;     // Reset des Langdruck-Flags
    }
  }
  if (fire4.fell()){
    actualFireButton = 4;
    //firePressedTime = millis();  
    //longPressDetected = false;
    if(!fire1.read() || !fire2.read() ||!fire3.read()){
      longPressDetected = true;
    }else{
      loadOrSave(actualFireButton);
      longPressDetected = false;     // Reset des Langdruck-Flags
    }
  }
}

void updateKeys(){

  // Dauer für Langdruck der Shift und LFOSelect in Millisekunden
  const unsigned long longPressDuration = 500;

  shift1.update();
  shift2.update();
  selectLFO.update();
  selectWaveForm.update();

  fire1.update();
  fire2.update();
  fire3.update();
  fire4.update();
  // Beginn des Shift1-Tastendrucks
  
  // Shift1 gedrückt
  if (shift1.fell()) {
      dataSaved = false;
      shift1PressStart = millis();
      shift1BankSelectActive = false;
  }

  // Bank Select nach einer Sekunde aktivieren
  if (!shift1.read() &&
      !shift1BankSelectActive &&
      millis() - shift1PressStart >= longPressDuration) {

      shift1BankSelectActive = true;
  }

  // LFOSelect gedrückt
  if (selectLFO.fell()) {
      dataSaved = false;
      selectLFOoptionFlagsPressStart = millis();
      selectLFOoptionFlagsActive = false;
  }

  // LFOSelect nach einer Sekunde aktivieren
  if (!selectLFO.read() &&
      !selectLFOoptionFlagsActive &&
      millis() - selectLFOoptionFlagsPressStart >= longPressDuration) {

      selectLFOoptionFlagsActive = true;
  }

 
  if (shift2.fell()) {
    dataSaved = false;
  }

  // fallende Flanke (Taster losgelassen)
  // LFO1 oder LFO2 wählen  
  if (selectLFO.rose()) {
    if (!selectLFOoptionFlagsActive && !dataSaved){
      lfoToggleState = (lfoToggleState + 1) % 3;
      modSelect = selectedModSelect();
      setWaveFormSwitch();
      setChangeState(0,0,0,0);
      selectLFOoptionFlagsActive = false;     // für den nächsten Druck zurücksetzen
    }
    
  }

  // Shift1 losgelassen
  // Button Bank Select (Shift1) – positive Flanke
  if (shift1.rose()) {

      // Nur bei kurzem Tastendruck und wenn nicht gespeichert wurde
      if (!shift1BankSelectActive && !dataSaved) {

          if (modSelect == 2) {
              modSelect = selectedModSelect();
          } else {
              modSelect = 2;
              // lfoToggleState = 0;
          }
          setChangeState(0,0,0,0);
      }
      // Für den nächsten Tastendruck zurücksetzen
      shift1BankSelectActive = false;
  }
  

  if (selectWaveForm.rose()) {
      setChangeState(0,0,0,0);
      enumWaveForm();
      showWaveOverlay();
  }

  selectedFireLedState = 0;

  bool shift1Down = !shift1.read();
  // Save erst melden, wenn Shift 1 nicht gedrückt ist, aber der Langdruck noch aussteht
  bool saveKey = !shift2.read() && !(shift1Down && !shift1BankSelectActive);


  // SHiftstate setzen
  // shiftState = combineBoolsToByte(!shift1.read(),!shift2.read(),!selectLFO.read(),0,0,0,0,0);
  shiftState = combineBoolsToByte(
    shift1BankSelectActive && shift1Down,
    saveKey,
    selectLFOoptionFlagsActive && !selectLFO.read(),
    0,0,0,0,0
  );
  
  //Shiftstate ist > 0 wenn irgendeine Shift-taste gedrückt ist, die eine 2.FUnktion während des Drückens haben soll
  
  static byte prevShift = 255;
  if (shiftState != prevShift) {
    if (shiftState == 1 || shiftState == 2) shiftSelectedFireButton = 0;
    if (shiftState == 2) saveConfirmation = false;
    prevShift = shiftState;
    requestDisplayUpdate();
  }
  
  
  if(shiftState == 1){ 
    // Shift 1 gedrückt: Bank wählen
    selectedFireLed = bank;
    selectedFireLedState = blinkState;
  }else if (shiftState == 2){
    // Shift 2 (save) gedrückt: aktueller Firebutton blinkt schnell zum Anzeigen des aktuellen Speicherplatzes
    selectedFireLed = actualFireButton;
    
    if((fire1.read() == LOW)||
      (fire2.read() == LOW)||
      (fire3.read() == LOW)||
      (fire4.read() == LOW)){
        // Sobald ein FIrebutton gedrückt, LED Dauerleuchten als Bestätigung
        selectedFireLedState = 1;
      }else{
        // nur Save gedrückt, Taste flimmert
        selectedFireLedState = blinkState;
      }
  }else if (shiftState == 4){
    // selectLFO gedrückt: Flags für zusätzliche Optionen werden sichtbar
    selectedFireLed = actualFireButton;
    selectedFireLedState = blinkState;
  } else{
    // IDLE: nur ab und zu den aktuellen FIrebutton blitzen lassen
    selectedFireLed = lastFireButtonPressed;
    selectedFireLedState = blinkState_slow;
    
  }

  updateFireKeys();

  bool soundWasRunning = runSound;

  // AnyfireButton = Tonerzeugung
  // Bedingungen: 
  // Firebutton gedrückt
  // keine Shifttaste
  // nicht nach einem Bankwechsel, sost dudelt es gleich los
  bool anyFireButtonPressed = ( 
    (
      (fire1.read() == LOW)||
      (fire2.read() == LOW)||
      (fire3.read() == LOW)||
      (fire4.read() == LOW)
    )&&(
      shiftState == 0 ||
      (shiftState == 4 && soundWasRunning)   // LFO-Taste gehalten: laufenden Ton nicht abbrechen
    )&&(
      bankBak == bank
    )
  );

  // globale Variable rundsound = wenn high, wird ein Ton abgespielt
  runSound = (anyFireButtonPressed || longPressDetected);
  
  if((runSound)&&(!longPressDetected)){
    lastFireButtonPressed = actualFireButton;
  }

  if(shiftState == 0){
    
    selectedFireLed = lastFireButtonPressed;
  }
  selectedFireLedState = runSound | selectedFireLedState;
}

// Hilfsfunktion zum einlesen und glätten
// Poti einlesen: Mittelwert aus 4 Messungen, Änderung erst ab 2 Schritten übernehmen
// einen MUX-Kanal lesen
int readMux(int ch) {
  digitalWrite(muxPinA, ch & 1);
  digitalWrite(muxPinB, ch & 2);
  digitalWrite(muxPinC, ch & 4);
  delayMicroseconds(10);                 // einschwingen lassen
  return analogRead(muxAdcPin);
}

// Echo-Potis: stärker geglättet, damit die Delaytime nicht eiert
int readEchoPot(int ch, int32_t &smooth, int &held) {
  int32_t raw = readMux(ch) * 16;
  if (smooth < 0) smooth = raw;          // erster Durchlauf
  smooth += (raw - smooth) / 8;
  int v = smooth / 16;
  if (abs(v - held) >= 3) held = v;
  return constrain(map(held, 6, 1017, 0, 1023), 0, 1023);
}

void updateEcho() {
  static int32_t sTime = -1, sFb = -1, sLevel = -1;
  static int hTime = 0, hFb = 0, hLevel = 0;

  float t = readEchoPot(echoTimePotPin, sTime, hTime) / 1023.0f;
  float ms = ECHO_MIN_MS + t * t * (ECHO_MAX_MS - ECHO_MIN_MS);   // links feiner
  uint32_t d = (uint32_t)(ms * (sampleRate / echoDiv) / 1000.0f);
  echoDelay = constrain(d, 2u, ECHO_SIZE - 2);

  echoFeedback = map(readEchoPot(echoFbPotPin,    sFb,    hFb),    0, 1023, 0, 256);  
  echoLevel    = map(readEchoPot(echoLevelPotPin, sLevel, hLevel), 0, 1023, 0, 256);
}

int readPotiFiltered(int pin, int &held) {
  int sum = 0;
  for (int i = 0; i < 4; i++) sum += readMux(pin);
  int v = sum / 4;
  if (abs(v - held) >= 2) held = v;
  return held;
}

// Poti 4 und 5: Hüllkurve, in jedem Modus aktiv.
// Werte aus dem Preset bleiben, bis am Poti gedreht wird.
void updateEnvPots(){
  static int heldTime = 0, heldAmount = 0;
  static int lastTime = -1, lastAmount = -1;

  int t = readPotiFiltered(envTimePotPin, heldTime);
  int a = readPotiFiltered(envAmpPotPin,  heldAmount);

  // static unsigned long lastPrint = 0;
  // if (millis() - lastPrint > 250) {
  //   lastPrint = millis();
  //   Serial.printf("Poti4 roh=%d gefiltert=%d Dauer=%.2f\n",
  //                 readMux(envTimePotPin), t, envelopeDuration);
  // }

  if (lastTime < 0) {                    // erster Durchlauf: nur merken
    lastTime = t;
    lastAmount = a;
    return;
  }

  bool changed = false;
  if (abs(t - lastTime) > potiTolerance) {
    envelopeDuration = constrain(mapFloat(t, 5, 1023, 1, 10), 1.0f, 10.0f);
    lastTime = t;
    changed = true;
  }
  if (abs(a - lastAmount) > potiTolerance) {
    int amount = constrain(map(a, 5, 1023, -100, 100), -100, 100);
    if (abs(amount) <= 3) amount = 0;    // kleine Raste in der Mitte
    envelopeAmplitude = amount;
    lastAmount = a;
    changed = true;
  }

  if (changed) {
    envViewActive = true;                // Hüllkurve anzeigen
    requestDisplayUpdate();
    displaySettleTime = millis() + OLED_SETTLE_DELAY;
    lastPotMoveTime = millis();
  }
}

void updatePotis(){

  // --------------------------------------------------
  // Potis einlesen
  // --------------------------------------------------

  static int heldPitch = 0, heldFreq = 0, heldAmp = 0;

  valPotiPitch   = readPotiFiltered(freqPotPin,    heldPitch);
  valPotiFreqLFO = readPotiFiltered(lfoFreqPotPin, heldFreq);
  valPotiAmpLFO  = readPotiFiltered(lfoAmpPotPin,  heldAmp);
  updateEnvPots();
  updateEcho();

  // static unsigned long lastPrint = 0;
  // if (millis() - lastPrint > 250) {
  //   lastPrint = millis();
  //   Serial.printf("Poti1 roh=%d gefiltert=%d \n", readMux(freqPotPin), valPotiPitch);
  // }

  // valPotiPitch   = readMux(freqPotPin);
  // valPotiFreqLFO = readMux(lfoFreqPotPin);
  // valPotiAmpLFO  = readMux(lfoAmpPotPin);


  // --------------------------------------------------
  // OLED-Aktivierung:
  // Hat sich irgendein Poti bewegt?
  // --------------------------------------------------

  // Neu nach Claude:
  if (abs(valPotiPitch   - oledPotiPitchBak)   > potiTolerance ||
      abs(valPotiFreqLFO - oledPotiFreqLFOBak) > potiTolerance ||
      abs(valPotiAmpLFO  - oledPotiAmpLFOBak)  > potiTolerance) {

    // Poti 2 oder 3 bewegt: zurück zur LFO-Summe
    if (abs(valPotiFreqLFO - oledPotiFreqLFOBak) > potiTolerance ||
        abs(valPotiAmpLFO  - oledPotiAmpLFOBak)  > potiTolerance) {
      envViewActive = false;
    }

    requestDisplayUpdate();
    displaySettleTime = millis() + OLED_SETTLE_DELAY;
    lastPotMoveTime = millis();            // neu

    oledPotiPitchBak   = valPotiPitch;
    oledPotiFreqLFOBak = valPotiFreqLFO;
    oledPotiAmpLFOBak  = valPotiAmpLFO;
  }
  

  // --------------------------------------------------
  // Poti-Erkennung für die Parameter
  // --------------------------------------------------

  if ((valPotiPitch < valPotiPitchBak - potiTolerance) ||
      (valPotiPitch > valPotiPitchBak + potiTolerance)) {
    potiPitchChanged = true;
  }


  if ((valPotiFreqLFO < valPotiFreqLFOBak - potiTolerance) ||
      (valPotiFreqLFO > valPotiFreqLFOBak + potiTolerance)) {
    potiFreqLFOChanged = true;
  }


  if ((valPotiAmpLFO < valPotiAmpLFOBak - potiTolerance) ||
      (valPotiAmpLFO > valPotiAmpLFOBak + potiTolerance)) {
    potiAmpLFOChanged = true;
  }
}

// Zyklische Timer
void blink(int interval) {
  // Speichere die aktuelle Zeit
  unsigned long currentMillis = millis();

  // Prüfe, ob das Intervall abgelaufen ist
  if (currentMillis - previousMillisLED >= interval) {
    // Speichere den aktuellen Zeitpunkt als letzten Zeitstempel
    previousMillisLED = currentMillis;

    // Ändere den LED-Zustand
    blinkState = !blinkState;
    blinkState_slow = 0;
    blinkCounter1++;
  }
  if(blinkCounter1 == 16){
    blinkCounter1 = 0;
    blinkState_slow = 1;
  }

}

void updateLEDs(){
  
  uint slice_num_led_green = pwm_gpio_to_slice_num(LEDLfo2);
  uint slice_num_led_red = pwm_gpio_to_slice_num(LEDLfo1);

  // LED Grün
  
  if(lfoToggleState == 0){
    pwm_set_chan_level(slice_num_led_green, pwm_gpio_to_channel(LEDLfo1), 0);
    if(lfovalue_finalLFO1 == -100){
      pwm_set_chan_level(slice_num_led_green, pwm_gpio_to_channel(LEDLfo2), 0);
    }else{
      pwm_set_chan_level(slice_num_led_green, pwm_gpio_to_channel(LEDLfo2),lfovalue_finalLFO1 * pwm_led);
    }
  }else if(lfoToggleState == 2){
    // Oszillator-Stufe: beide Farben dauerhaft an
    pwm_set_chan_level(slice_num_led_green, pwm_gpio_to_channel(LEDLfo2), pwm_led);
    pwm_set_chan_level(slice_num_led_red, pwm_gpio_to_channel(LEDLfo1), pwm_led);
  }else{
    pwm_set_chan_level(slice_num_led_green, pwm_gpio_to_channel(LEDLfo2), 0);
    pwm_set_chan_level(slice_num_led_red, pwm_gpio_to_channel(LEDLfo1),lfovalue_finalLFO2 * pwm_led);
  }
  
  
  // LEDs an Pin
  
  // digitalWrite(LEDShift1,modSelect == 2);
  digitalWrite(LED_BUILTIN, blinkState);

  digitalWrite(LEDShift1,modSelect == 2);
  digitalWrite(LEDSave,shiftState == 2 && blinkState);
  

  if(shiftState == 4){
    digitalWrite(LEDFire1,optionFlags & 0b00000001);
    digitalWrite(LEDFire2,optionFlags & 0b00000010);
    digitalWrite(LEDFire3,optionFlags & 0b00000100);
    digitalWrite(LEDFire4,optionFlags & 0b00001000);
  }else{
    digitalWrite(LEDFire1,selectedFireLedState && selectedFireLed == 1);
    digitalWrite(LEDFire2,selectedFireLedState && selectedFireLed == 2);
    digitalWrite(LEDFire3,selectedFireLedState && selectedFireLed == 3);
    digitalWrite(LEDFire4,selectedFireLedState && selectedFireLed == 4);
  }
}
 

void setWaveFormSwitch(){
  // Übertragen des aktuellen LFO auf den LFO-Selekt-LED's, aber nur wenn der Schalter nicht geändert wurde
  switch (lfoToggleState) {
  case 0:
    valLfoWaveformSwitch = lfo1Waveform;
    break;
  case 1:
    valLfoWaveformSwitch = lfo2Waveform;
    break;
  case 2:
    valLfoWaveformSwitch = outWaveform;
    break;
  }
}

String extractArgument(String inputString){
  // Position der ersten Klammer '(' und der schließenden Klammer ')'
  int startIndex = inputString.indexOf('(');
  int endIndex = inputString.indexOf(')');

  // Überprüfen, ob beide Klammern vorhanden sind
  if (startIndex != -1 && endIndex != -1 && endIndex > startIndex) {
    // Extrahiere den Teilstring zwischen den Klammern
    String extractedString = inputString.substring(startIndex + 1, endIndex);
    return extractedString;
    // Serial.println("Extrahierter Teilstring: " + extractedString);
  } else {
    return "";
  }
}


void readSerial(){
  while (Serial.available() > 0) {
    char empfangenesZeichen = Serial.read(); // Ein einzelnes Zeichen lesen

    // Wenn das empfangene Zeichen ein Zeilenende ('\n') ist, gilt die Zeichenkette als vollständig
    if (empfangenesZeichen == '\n') {
      receiveStrComplete = true;
    } else {
      receiveStr += empfangenesZeichen; // Zeichen an die Zeichenkette anhängen
    }
  }

  // Wenn die Zeichenkette vollständig empfangen wurde, diese anzeigen
  if (receiveStrComplete) {

    // StaticJsonDocument<200> dataSet1;
    // StaticJsonDocument<200> dataSet2;

    JsonDocument dataSet1;
    JsonDocument dataSet2;

    if(receiveStr == "receiveDump"){
        // Verschachtelt
      // JsonObject receiveDumpDataSet = dataSet1.createNestedObject("dump");
      JsonObject receiveDumpDataSet = dataSet1["dump"].to<JsonObject>();   // war: dataSet1.createNestedObject("dump")
      for (int i = 1; i <= 16; i++) {
        String _fileName = "fire"+String(i)+".json";

        String _number = String(i);
        String _json = readSettings(_fileName);
        // Deserialisiere den JSON-String
        DeserializationError error = deserializeJson(dataSet2, _json);
        //Serial.println(_fileName);
        // receiveDumpDataSet[_fileName] = dataSet2;
        receiveDumpDataSet[_number] = dataSet2;
      }
      // Erstelle einen JSON-String
      String jsonString;
      serializeJson(dataSet1, jsonString);
      Serial.println(jsonString);
    }
    
    // Universelle Funktion zum Empfangen separater Speicherbereiche 
    if (receiveStr.startsWith("receive_")) {
      int idx = receiveStr.substring(8).toInt();
      if (idx >= 1 && idx <= 16) {
        String _fileName = "fire" + String(idx) + ".json";
        String _json = readSettings(_fileName);
    
        DeserializationError error = deserializeJson(dataSet1, _json);
        if (error) {
          Serial.print("Deserialization failed: ");
          Serial.println(error.f_str());
          return;
        }
    
        String jsonString;
        serializeJson(dataSet1, jsonString);
        Serial.println(jsonString);
      } else {
        Serial.println("Index out of range (1-16)");
      }
    }
 

    if(receiveStr.substring(0, 10) == "setdefault"){
      // extractArgument();
      // Serial.println(extractArgument(receiveStr));
      setDefaultDataSet();
      //  deleteSettings(String configFile)
    }
    if(receiveStr.substring(0, 10) == "deleteFile"){
      // extractArgument();
       Serial.println("DELETE "+extractArgument(receiveStr));
       deleteSettings(extractArgument(receiveStr));
    }

    if(receiveStr.startsWith("load(")){
      // Beispiel: load({"pitch":1000,"lfoFreq":10,"lfoAmount":50,"lfo2Freq":5,"lfo2Amount":50,"envTime":2,"envAmount":0,"waveform":0,"waveform2":0,"dutyCycle":50}) 
      
      String cmd = extractArgument(receiveStr);
      //Serial.println(_json);
      //JSON2values(_json);

      // Inhalt in den Klammern extrahieren: "1:{...}"
      int start = cmd.indexOf('(') + 1;
      int end = cmd.lastIndexOf(')');
      String inner = cmd.substring(start, end);

      // Split bei ':' → Slot | JSON
      int colon = inner.indexOf(':');
      if (colon == -1) {
        //Serial.println("Fehler: kein ':' gefunden");
        return;
      }

      String slotStr = inner.substring(0, colon);
      String jsonStr = inner.substring(colon + 1);

      String fileName = "fire"+String(slotStr)+".json";

      bool success = writeSettings(jsonStr,fileName);

      int slot = slotStr.toInt();

      Serial.println("");
      Serial.print("Saved slot ");
      Serial.print(slot);
      Serial.print(" → ");
      Serial.print(fileName);
      Serial.print(" → ");
      Serial.print(success ? "OK" : "FAIL");

    }

    if (receiveStr.startsWith("load_dump")) {
      String cmd = extractArgument(receiveStr);
    
      // Versuche, den JSON-Inhalt zu deserialisieren
      // StaticJsonDocument<4096> doc; // Größe ggf. anpassen
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, cmd);
    
      if (error) {
        Serial.print("JSON Deserialization failed: ");
        Serial.println(error.f_str());
      } else {
        JsonObject dump = doc["dump"];
        for (JsonPair kv : dump) {
          String slot = kv.key().c_str(); // z.B. "1", "2", ...
          JsonObject slotData = kv.value().as<JsonObject>();
    
          // Serialisiere das Objekt wieder zu einem String
          String jsonOut;
          serializeJson(slotData, jsonOut);
    
          String fileName = "fire" + slot + ".json";
          bool success = writeSettings(jsonOut, fileName);

          Serial.println("");
          Serial.print("Saved slot ");
          Serial.print(slot);
          Serial.print(" → ");
          Serial.print(fileName);
          Serial.print(" → ");
          Serial.print(success ? "OK" : "FAIL");
        }
      }
    }
    
    // Die Zeichenkette zurücksetzen, um eine neue zu empfangen
    receiveStr = "";
    receiveStrComplete = false;
  }
}

void setup_display(){
  // Setup Oled Display

  Wire.setSDA(0);
  Wire.setSCL(1);
  Wire.begin();
  Wire.setClock(500000);

  oled.init();
  oled.clear();
  oled.setCursor(0, 0);

// Außenrahmen
  oled.rect(0, 0, 127, 63, OLED_STROKE);

  // Hauptschrift
  oled.setScale(2);
  oled.setCursor(30, 2);
  oled.print("DUB-IY");

  // Versionsnummer
  oled.setScale(1);
  oled.setCursor(2, 6);
  oled.print("V");
  oled.print(VER);

  oled.update();
  delay(1000);
}

void requestDisplayUpdate() {
  displayDirty = true;
}

// Test: automatischer Zoom
// Weicher Zoom der LFO-Vorschau (läuft nur auf Core 1)
const float ZOOM_N_LOW    = 3.0;            // außerhalb von 3 bis 5 sichtbaren Perioden wird nachgezoomt
const float ZOOM_N_HIGH   = 5.0;
const float ZOOM_N_TARGET = 4.0;            // Ziel beim Nachzoomen
const unsigned long ZOOM_HOLD_MS = 400;     // so lange nach der letzten Potibewegung nicht zoomen
const float ZOOM_TAU_MS   = 150.0;          // Zeitkonstante der weichen Anpassung

float zoomWindow = 0;                       // aktuelle Fensterlänge in Sekunden (0 = noch nicht gesetzt)
unsigned long zoomLastUpdate = 0;
bool zoomAnimating = false;

void updateZoom(unsigned long now) {
  float f1 = lfo1Frequency;
  if (f1 < 0.01) f1 = 0.01;
  float T1 = 2.0 / f1;                      // Periodendauer von LFO1 in Sekunden

  if (zoomWindow <= 0.0) {                  // erster Aufruf: ohne Animation auf den Zielwert
    zoomWindow = ZOOM_N_TARGET * T1;
    zoomLastUpdate = now;
    return;
  }

  float dt = (float)(now - zoomLastUpdate);
  zoomLastUpdate = now;
  if (dt > 50.0) dt = 50.0;                 // Schutz gegen Sprünge nach langen Pausen

  // Beim Drehen: Zoom eingefroren, laufende Animation abbrechen
  if ((now - lastPotMoveTime) < ZOOM_HOLD_MS) {
    zoomAnimating = false;
    return;
  }

  float N = zoomWindow / T1;                // so viele LFO1-Perioden sind gerade sichtbar

  if (!zoomAnimating) {
    if (N >= ZOOM_N_LOW && N <= ZOOM_N_HIGH) return;   // passt schon, nichts tun
    zoomAnimating = true;                               // Nachzoomen starten
  }

  // Weich zum Ziel, im Logarithmus gerechnet: große und kleine Zoomsprünge wirken gleich schnell
  float target = ZOOM_N_TARGET * T1;
  float k = 1.0 - expf(-dt / ZOOM_TAU_MS);
  zoomWindow = expf(logf(zoomWindow) + (logf(target) - logf(zoomWindow)) * k);

  if (fabsf(logf(zoomWindow / target)) < 0.01) {        // angekommen
    zoomWindow = target;
    zoomAnimating = false;
  }
}


// Neue Version läuft nur noch auf CORE1
void updateDisplay() {

  unsigned long now = millis();

  // --------------------------------------------------
  // Änderung des Shift-Status erkennen
  // --------------------------------------------------
 
  static byte rawShift = 255;
  static unsigned long rawShiftSince = 0;
  static byte stableShift = 255;

  if (shiftState != rawShift) {              // Rohwert hat sich geändert: Zeitmessung neu starten
    rawShift = shiftState;
    rawShiftSince = now;
  }

  if (rawShift != stableShift && (now - rawShiftSince) >= 60) {
    stableShift = rawShift;                  // erst nach 60 ms Ruhe übernehmen
    /*
    if (stableShift == 1 || stableShift == 2) {
      shiftSelectedFireButton = 0;
      if (stableShift == 2) saveConfirmation = false;
    }
    */
    displayDirty = true;
  }
  // --------------------------------------------------
  // Display-Update nach Poti-Bewegung
  // --------------------------------------------------

  if (displaySettleTime && now >= displaySettleTime) {
    displaySettleTime = 0;
    displayDirty = true;
  }

  // --------------------------------------------------
  // Wellenform-Einblendung (1 Sekunde), Shift-Bildschirme haben Vorrang
  // --------------------------------------------------

  if (waveOverlayActive) {
    bool shiftScreen = (stableShift >= 1 && stableShift <= 4);
    if (!shiftScreen && millis() - waveOverlayStart < WAVE_OVERLAY_MS) {
      if (waveOverlayDirty && millis() - waveOverlayStart >= 20) {
        waveOverlayDirty = false;
        drawWaveOverlay();
      }
      return;
    }
    waveOverlayActive = false;
    displayDirty = true;                       // normale Anzeige wiederherstellen
  }

  // --------------------------------------------------
  // Sonderbildschirme: Bank Select, Save, Reset
  // --------------------------------------------------

  if (stableShift == 1 || stableShift == 2 ||  stableShift == 3 || stableShift == 4) {


    if (!displayDirty) return;

    if (now - previousMillisDisplay < OLED_UPDATE_INTERVAL) return;

    displayDirty = false;
    previousMillisDisplay = now;

    if (stableShift == 1) {
      drawBankSelectScreen();
    }
    else if (stableShift == 2) {
      drawSaveScreen();
    }
    else if (stableShift == 3) {
      drawResetScreen();
    }
    else if (stableShift == 4) {
      drawLFOOptionsScreen();
    }

    return;
  }

  // --------------------------------------------------
  // Normale Displaysteuerung
  // --------------------------------------------------

  updateZoom(now);

  static bool wasLive = false;

  bool live = runSound || zoomAnimating; // beim Ton oder beim weichen Zoomen laufend neu zeichnen

  if (wasLive && !live) {
    displayDirty = true; // ein letztes Bild ohne Punkt und Balken
  }

  wasLive = live;

  if (!displayDirty && !live) return;

  if (now - previousMillisDisplay < OLED_UPDATE_INTERVAL) return;

  displayDirty = false;
  previousMillisDisplay = now;

  drawOLEDWaveform();
}


// Kleines Wellenform-Symbol (2 Perioden) in das Rechteck x..x+w, y..y+h-1
// void drawWaveIcon(int x, int y, int w, int h, eLfoWaveform wf) {
//   const float periods = 2.0;
//   float perW = (float)w / periods;
//   int prevY = 0;

//   for (int px = 0; px < w; px++) {
//     float phase = fmodf(px / perW, 1.0);

//     float v = 0.0;
//     switch (wf) {
//       case SQUARE:   v = (phase >= 0.25 && phase < 0.75) ? 1.0 : 0.0; break;   // wie im LFO: erst low
//       case TRIANGLE: v = (phase < 0.5) ? phase * 2.0 : 2.0 - phase * 2.0; break;
//       case SAWTOOTH: v = 1.0 - phase; break;                                   // fallend wie im LFO
//     }

//     int py = y + (h - 1) - (int)(v * (h - 1) + 0.5);

//     if (px > 0) oled.line(x + px - 1, prevY, x + px, py);
//     else        oled.dot(x + px, py);

//     prevY = py;
//   }
// }

// Kleines Wellenform-Symbol (2 Perioden) in das Rechteck x..x+w, y..y+h-1; inverted = weiß hinterlegt, Kurve schwarz
void drawWaveIcon(int x, int y, int w, int h, eLfoWaveform wf, bool inverted) {
  const float periods = 2.0;
  float perW = (float)w / periods;
  int prevY = 0;

  const byte ink = inverted ? OLED_CLEAR : OLED_FILL;      // Farbe der Kurve

  if (inverted) {
    int yBot = (y + h < 63) ? y + h : 63;                  // nicht über den unteren Displayrand hinaus
    oled.rect(x - 2, y - 1, x + w + 1, yBot, OLED_FILL);   // weißer Hintergrund mit Rand
  }

  for (int px = 0; px < w; px++) {
    float phase = fmodf(px / perW, 1.0);

    float v = 0.0;
    switch (wf) {
      case SQUARE:   v = (phase >= 0.25 && phase < 0.75) ? 1.0 : 0.0; break;
      case TRIANGLE: v = (phase < 0.5) ? phase * 2.0 : 2.0 - phase * 2.0; break;
      case SAWTOOTH: v = 1.0 - phase; break;
    }

    int py = y + (h - 1) - (int)(v * (h - 1) + 0.5);

    if (px > 0) oled.line(x + px - 1, prevY, x + px, py, ink);
    else        oled.line(x + px, py, x + px, py, ink);    // Startpunkt als Linie der Länge 0

    prevY = py;
  }
}

// Kleines Rechtecksymbol (2 Perioden) mit der Pulsbreite dutyPercent
void drawDutyIcon(int x, int y, int w, int h, float dutyPercent, bool inverted) {
  const float periods = 2.0;
  float perW = (float)w / periods;
  int prevY = 0;

  const byte ink = inverted ? OLED_CLEAR : OLED_FILL;      // Farbe der Kurve

  if (inverted) {
    int yBot = (y + h < 63) ? y + h : 63;                  // nicht über den unteren Displayrand hinaus
    oled.rect(x - 2, y - 1, x + w + 1, yBot, OLED_FILL);   // weißer Hintergrund mit Rand
  }

  for (int px = 0; px < w; px++) {
    float phase = fmodf(px / perW, 1.0);
    int py = (phase < dutyPercent / 100.0) ? y : y + h - 1;     // high = oben

    if (px > 0) oled.line(x + px - 1, prevY, x + px, py, ink);
    else        oled.line(x + px, py, x + px, py, ink);

    prevY = py;
  }
}

void drawBottomBar() {
  // Unten: Wellenform-Symbole mit Amplitude, links LFO1, Mitte LFO2, rechts Oszillator
  oled.setCursor(0, 7);
  //oled.invertText(modSelect == 0);        // aktuell mit den Potis bearbeiteter LFO: Label invertiert
  oled.print("1");
  oled.invertText(false);
  //drawWaveIcon(9, 56, 24, 8, lfo1Waveform);
  drawWaveIcon(9,  56, 24, 7, lfo1Waveform, modSelect == 0);
  //oled.setCursor(36, 7);
  //oled.print((int)lfo1Amplitude);
  

  // Mitte: LFO2
  oled.setCursor(47, 7);
  oled.print("2");
  drawWaveIcon(56, 56, 24, 7, lfo2Waveform, modSelect == 1);

  // Rechts: Oszillator
  oled.setCursor(93, 7);
  oled.print("O");
  if (outWaveform == SQUARE) {
    drawDutyIcon(102, 56, 24, 7, duty, modSelect == 3);      // Rechteck mit aktuellem Duty-Cycle
  } else {
    drawWaveIcon(102, 56, 24, 7, (eLfoWaveform)outWaveform, modSelect == 3);
  }
}

// Vollbild: Überschrift, große Wellenform
void drawWaveOverlay() {
  const char* titles[] = { "LFO1", "LFO2", "Oscillator" };
  byte src = waveOverlaySource;
  byte wf  = waveOverlayWave;

  oled.clear();

  oled.setScale(2);                                    // 12 Pixel pro Zeichen
  oled.setCursor((128 - (int)strlen(titles[src]) * 12) / 2, 0);
  oled.print(titles[src]);
  oled.setScale(1);

  if (src == 2 && wf == SQUARE) drawDutyIcon(14, 22, 100, 28, duty, false);
  else                          drawWaveIcon(14, 22, 100, 28, (eLfoWaveform)wf, false);

  drawBottomBar();                       // unten wie im Hauptbildschirm

  oled.update();
}

// LFO-Vorschau, normal (withEnv = false) oder mit angewandter Hüllkurve (withEnv = true)
void drawLfoPreview(int left, int right, int top, int bottom, bool withEnv)
{
  const float displayMin = 0.0;
  const float displayMax = 2.0;
  const float valueRange = displayMax - displayMin;
  const float MUTE_MARK  = -100.0;
  const float ENV_TAIL_PERIODS = 2.5;      // so viele LFO1-Perioden mit konstanter Endgeschwindigkeit bleiben hinter der Hüllkurve sichtbar
  // Schnappschuss: Core 0 ändert die Parameter laufend, während hier gezeichnet wird
  const float f1         = lfo1Frequency;
  const float a1         = lfo1Amplitude;
  const float a2         = lfo2Amplitude;
  const eLfoWaveform wf1 = lfo1Waveform;
  const eLfoWaveform wf2 = lfo2Waveform;
  const byte flags       = optionFlags;
  const float f2         = syncedLfo2Frequency(f1, lfo2Frequency, flags);
  const float livePhase  = liveLfo1Phase;
  const bool playing     = runSound;

  // Hüllkurve: Geschwindigkeitsfaktor läuft linear von s0 auf s1 in envT Sekunden, danach konstant
  const float envDur = (envelopeDuration < 0.1) ? 0.1 : envelopeDuration;
  const float envA   = envelopeAmplitude / 100.0;
  const float s0     = 1.0 + 0.95 * envA;
  const float s1     = 1.0 - 0.95 * envA;
  const float envT   = 5.0 / envDur;
  const float envNow = envelopeValue;            // 1 = Start, 0 = Ende

  // Fenster = Hüllkurvendauer + ein kurzes Stück mit konstanter Endgeschwindigkeit
  const float f1Safe   = (f1 < 0.01) ? 0.01 : f1;
  const float s1Safe   = (s1 < 0.05) ? 0.05 : s1;
  float envTail = ENV_TAIL_PERIODS * 2.0 / (f1Safe * s1Safe);   // so lange dauern die gewünschten Perioden bei Endgeschwindigkeit
  if (envTail < 0.1 * envT) envTail = 0.1 * envT;                // mindestens 10 % des Fensters, damit das Ende sichtbar bleibt
  if (envTail > 0.5 * envT) envTail = 0.5 * envT;                // höchstens halb so lang wie die Hüllkurve
  const float envWindow = envT + envTail;


  auto getWaveformValue = [](eLfoWaveform waveform, float phase) -> float
  {
    phase -= floor(phase);
    switch (waveform)
    {
      case SQUARE:   return (phase >= 0.25 && phase < 0.75) ? 1.0 : 0.0;
      case TRIANGLE: return (phase < 0.5) ? phase * 2.0 : 2.0 - phase * 2.0;
      case SAWTOOTH: return 1.0 - phase;
    }
    return 0.0;
  };

  auto triangleValue = [](float phase) -> float
  {
    phase -= floor(phase);
    return (phase < 0.5) ? phase * 2.0 : 2.0 - phase * 2.0;
  };

  auto getLFO1Multiplier = [&](float phase) -> float
  {
    float amplitudeFactor = a1 / 100.0;
    if (flags & 0b00000100) amplitudeFactor *= 2.0;

    float rawValue;

    if (wf1 == SQUARE && a1 < 0)
    {
      float tri = triangleValue(phase);

      if (a1 <= -100.0)                       // Zerhacker: zweite Hälfte der Dreieck-Rampe = Ton aus
        return (tri <= 0.5) ? 1.0 : MUTE_MARK;

      if (tri < 0.25)      rawValue = 0.0;    // 3-Stufen-Raster
      else if (tri < 0.75) rawValue = 0.5;
      else                 rawValue = 1.0;
    }
    else
    {
      rawValue = getWaveformValue(wf1, phase);
    }

    return (((rawValue - 0.5) * 1.5) * amplitudeFactor) + 1.0;
  };

  auto getLFO2Multiplier = [&](float phase) -> float
  {
    return (((getWaveformValue(wf2, phase) - 0.5) * 1.5) * (a2 / 100.0)) + 1.0;
  };

  const float W = withEnv ? envWindow : zoomWindow;      // Zeitfenster definieren

  // Effektive Zeit unter der Hüllkurve: Integral der LFO-Geschwindigkeit
  auto envTime = [&](float t) -> float
  {
    if (!withEnv) return t;
    if (t <= envT) return s0 * t + (s1 - s0) * t * t / (2.0 * envT);
    return (s0 + s1) * envT / 2.0 + s1 * (t - envT);
  };

  // Produkt der Multiplikatoren an der Position xNorm (0..1) im Fenster; MUTE_MARK = Ton aus
  auto combinedAt = [&](float xNorm) -> float
  {
    float tau = envTime(xNorm * W);
    float m1  = getLFO1Multiplier(tau * f1 / 2.0);
    if (m1 == MUTE_MARK) return MUTE_MARK;
    return m1 * getLFO2Multiplier(tau * f2 / 2.0);
  };

  auto yOf = [&](float v) -> int
  {
    int y = bottom - (int)(((v - displayMin) / valueRange) * (bottom - top));
    if (y < top)    y = top;
    if (y > bottom) y = bottom;
    return y;
  };

  if (!withEnv)
  {
    // Normale Kurve: ein Wert pro Pixel, mit Linien verbunden
    bool previousValid = false;
    int previousY = 0;

    for (int x = left; x <= right; x++)
    {
      float v = combinedAt((float)(x - left) / (float)(right - left));

      if (v == MUTE_MARK) { previousValid = false; continue; }

      int y = yOf(v);
      if (previousValid) oled.line(x - 1, previousY, x, y);
      else               oled.dot(x, y);

      previousY = y;
      previousValid = true;
    }
  }
  else
  {
    // Dichte Kurve: pro Pixelspalte mehrere Teilwerte, von Minimum bis Maximum eine senkrechte Linie
    const int SUB = 6;
    bool prevValid = false;
    int prevLastY = 0;

    for (int x = left; x <= right; x++)
    {
      int yMin = 10000, yMax = -1, lastY = 0;
      bool any = false;

      for (int s = 0; s < SUB; s++)
      {
        float xs = x + (float)s / SUB;
        float v = combinedAt((xs - left) / (float)(right - left));
        if (v == MUTE_MARK) continue;

        int y = yOf(v);
        if (y < yMin) yMin = y;
        if (y > yMax) yMax = y;
        lastY = y;
        any = true;
      }

      if (!any) { prevValid = false; continue; }

      if (prevValid)                              // lückenlos an die Vorgängerspalte anschließen
      {
        if (prevLastY < yMin) yMin = prevLastY;
        if (prevLastY > yMax) yMax = prevLastY;
      }

      if (yMin == yMax) oled.dot(x, yMin);
      else              oled.line(x, yMin, x, yMax);

      prevLastY = lastY;
      prevValid = true;
    }

    // Wo die Hüllkurve endet (gepunktet)
    int xEnd = left + (int)(envT / W * (right - left));
    if (xEnd < right - 1) {
      for (int y = top; y <= bottom; y += 3) oled.dot(xEnd, y);
    }

    // Wo sie gerade steht, solange der Ton läuft
    if (playing)
    {
      float tNow = (1.0 - envNow) * envT;
      float frac = tNow / W;
      if (frac > 1.0) frac = 1.0;
      int xNow = left + (int)(frac * (right - left));
      oled.line(xNow, top, xNow, bottom);
    }
  }

  // Wandernder Punkt nur in der normalen Vorschau
  if (!withEnv && playing)
  {
    const int r = 2;                                    // Radius: 1 = 3x3, 2 = 5x5, 3 = 7x7 Pixel

    float N = W * f1 / 2.0;                             // Anzahl der gezeigten LFO1-Perioden
    if (N < 0.1) N = 0.1;
    float xNorm = fmodf(livePhase, N) / N;
    int xDot    = left + (int)(xNorm * (right - left));
    xDot        = constrain(xDot, left + r + 1, right - r - 1);

    float v  = combinedAt(xNorm);
    int yDot = (v == MUTE_MARK) ? bottom : yOf(v);

    oled.rect(xDot - r - 1, yDot - r - 1, xDot + r + 1, yDot + r + 1, OLED_CLEAR);
    oled.rect(xDot - r,     yDot - r,     xDot + r,     yDot + r,     OLED_FILL);
  }
}


// Textzeile direkt unter der Kopfzeile, die die Hüllkurvenparameter anzeigt
void drawEnvelopeText() {
  float dur = (envelopeDuration < 0.1) ? 0.1 : envelopeDuration;
  float a   = envelopeAmplitude / 100.0;

  // oled.setCursor(105, 1);

  // oled.print(5.0 / dur, 1);
  // oled.print("s");
  char buf[8];
  formatTime(buf, sizeof(buf), 5.0 / dur); 
  printRight(1, buf);
}

// Balken: aktuelle Tonfrequenz (logarithmisch 20 Hz .. 16 kHz), Strich = Basisfrequenz
void drawFreqBar(int xLeft, int xRight, int yTop, int yBottom) {
  float lm = liveModFreq;
  auto xOf = [&](float f) -> int {
    if (f < minValMod) f = minValMod;
    if (f > maxValMod) f = maxValMod;
    float pos = (log10f(f) - log10f(minValMod)) / (log10f(maxValMod) - log10f(minValMod));
    return xLeft + (int)(pos * (xRight - xLeft));
  };

  oled.rect(xLeft, yTop, xRight, yBottom, OLED_STROKE);

  if (runSound && lm > 0) {
    int xf = xOf(lm);
    if (xf > xLeft + 1) oled.rect(xLeft + 1, yTop + 1, xf, yBottom - 1, OLED_FILL);
  }

  int xb = xOf(baseFrequency);
  oled.line(xb, yTop, xb, yBottom );
}


// Zeichnet die vier Fire-Speicherplätze
void drawFireSlotBoxes(byte selectedButton) {

  const int boxWidth = 24;
  const int boxTop = 40;
  const int boxBottom = 61;
  const int startX = 4;
  const int boxGap = 8;

  for (byte i = 0; i < 4; i++) {

    int x = startX + i * (boxWidth + boxGap);

    // Tatsächliche Speicherplatznummer 1 bis 16
    byte slotNumber = (bank - 1) * 4 + i + 1;

    bool selected = (selectedButton == i + 1);

    // Rechteck zeichnen
    if (selected) {
      oled.rect(
        x,
        boxTop,
        x + boxWidth - 1,
        boxBottom,
        OLED_FILL
      );
    } else {
      oled.rect(
        x,
        boxTop,
        x + boxWidth - 1,
        boxBottom,
        OLED_STROKE
      );
    }

    // Nummer mittig platzieren
    int textWidth = (slotNumber < 10) ? 6 : 12; // wenn 2stellig, dann 12 Pixel breit, sonst 6 Pixel
    int textX = x + (boxWidth - textWidth) / 2;

    oled.setCursor(textX, 6);

    // Schrift im gefüllten Rechteck invertieren
    oled.invertText(selected);
    oled.print(slotNumber);
    oled.invertText(false);
  }
}

// Screen, wenn Shift1 + Shift2 gedrückt wird (Reset)
void drawResetScreen() {

  oled.clear();

  // Überschrift
  oled.setScale(2);
  oled.setCursor(38, 0);
  oled.print("RESET");

  oled.setScale(1);

  // Status LFO2
  oled.setCursor(18, 3);
  oled.print("LFO2: OFF");

  // Status Envelope
  oled.setCursor(18, 5);
  oled.print("ENVELOPE: OFF");

  oled.update();
}

// LFO-Optionen-Bildschirm (ShiftState == 4)
void drawLFOOptionsScreen() {

  oled.clear();

  // --------------------------------------------------
  // Überschrift
  // --------------------------------------------------

  oled.setScale(1);
  //oled.setCursor(0, 0);
  //oled.print("LFO-Optionen");

  // Trennlinie unter der Überschrift
  // oled.line(0, 8, 127, 10);

  // --------------------------------------------------
  // Optionstexte und zugehörige Bitmasken
  // --------------------------------------------------

  const char* optionNames[4] = {
    "LFO2 Restart",
    "LFO2 Sync",
    "LFO1 Amp x2",
    "no function"
  };

  const byte optionMasks[4] = {
    0b00000001,
    0b00000010,
    0b00000100,
    0b00001000
  };

  const byte rowPositions[4] = {1, 3, 5, 7};
  const byte rowHeights = 8;
  const byte rectHeight = 10;

  for (byte i = 0; i < 4; i++) {

    byte row = rowPositions[i];
    bool active = (optionFlags & optionMasks[i]);

    // Aktivierte Option: gesamte Zeile invertieren
    if (active) {
      oled.rect(0, row * rowHeights - 4, 127, min(row * rowHeights + rectHeight, 63), OLED_FILL); // Mit Begrenzung, damit die Box nicht über den Rand hinausgeht
      oled.invertText(true);
    }

    // Bezeichnung
    oled.setCursor(15, row);
    oled.print(optionNames[i]);

    // Status
    oled.setCursor(0, row);
    oled.print(String(i + 1));

    oled.invertText(false);
  }
  //oled.setScale(1);
  oled.update();
}

// Bank-Select-Bildschirm

void drawBankSelectScreen() {

  oled.clear();

  // --------------------------------------------------
  // Überschrift: Aktuell gewählte Bank
  // --------------------------------------------------

  oled.setScale(2);
  oled.setCursor(30, 0);
  oled.print("Bank ");
  oled.print(bank);

  oled.setScale(1);

  // --------------------------------------------------
  // Fire-Button-Nummern oberhalb der Rechtecke
  // --------------------------------------------------

  const int boxWidth = 24;
  const int startX = 4;
  const int boxGap = 8;

  for (byte i = 0; i < 4; i++) {

    int x = startX + i * (boxWidth + boxGap);

    // Fire-Button-Nummer 1 bis 4
    oled.setCursor(x + 9, 3);
    oled.print(i + 1);
  }

  // --------------------------------------------------
  // Vier Speicherplätze der gewählten Bank
  // --------------------------------------------------

  drawFireSlotBoxes(bank);

  oled.update();
}

// Save-Bildschirm
void drawSaveScreen() {

    oled.clear();

    // --------------------------------------------------
    // Überschrift / Speicherbestätigung
    // --------------------------------------------------

    if (saveConfirmation) {

        oled.setScale(2);
        oled.setCursor(25, 0);

        if (saveSucceeded) {
            oled.print("Saved!");
        } else {
            oled.print("ERROR!");
        }

        oled.setScale(1);
        oled.setCursor(30, 3);

        if (saveSucceeded) {
            oled.print("to Fire ");
            oled.print(savedFireNumber);
        } else {
            oled.print("Save failed");
        }

    } else {

        oled.setScale(2);
        oled.setCursor(0, 0);
        oled.print("Save to...");

        oled.setScale(1);
    }

    // --------------------------------------------------
    // Vier Fire-Speicherplätze
    // --------------------------------------------------

    drawFireSlotBoxes(shiftSelectedFireButton);

    oled.update();
}

// Hilfsfunktionen zum Anzeigen einer Textzeile auf dem OLED-Display
// Text rechtsbündig in einer Textzeile ausgeben (6 Pixel pro Zeichen bei Schriftgröße 1)

// void printRight(int row, const char* text) {
//   int x = 128 - (int)strlen(text) * 6;
//   if (x < 0) x = 0;
//   oled.setCursor(x, row);
//   oled.print(text);
// }

// Text rechtsbündig in einer Textzeile, mit schwarzem Hintergrund (überdeckt die Kurve darunter)
void printRight(int row, const char* text) {
  int w = (int)strlen(text) * 6;
  int x = 128 - w;
  if (x < 2) x = 2;
  int y = row * 8;

  int yTop = (y > 0) ? y - 1 : 0;                      // 1 Pixel Rand oben und unten
  int yBot = (y + 8 < 63) ? y + 8 : 63;
  oled.rect(x - 2, yTop, 127, yBot, OLED_CLEAR);       // schwarzer Balken bis zum Displayrand

  oled.setCursor(x, row);
  oled.print(text);
}

// Zeit als Text: unter 1 s in ms, darüber in Sekunden mit einer Nachkommastelle
void formatTime(char* buf, size_t n, float seconds) {
  if (seconds < 1.0) {
    snprintf(buf, n, "%dms", (int)(seconds * 1000.0 + 0.5));
  } else if (seconds < 10.0) {
    int tenths = (int)(seconds * 10.0 + 0.5);
    snprintf(buf, n, "%d.%ds", tenths / 10, tenths % 10);
  } else {
    snprintf(buf, n, "%ds", (int)(seconds + 0.5));
  }
}

void drawOLEDWaveform(){
  const int graphLeft   = 0;
  const int graphRight  = 127;
  const int graphTop    = 11; // 11
  const int graphBottom = 52;

  oled.clear();

  // ------------------------------------------------------------
  // Kopfzeile
  // ------------------------------------------------------------

  oled.setScale(1);              // danach wieder normale Schriftgröße

  drawFreqBar(0, 35, 0, 5);            // Balken links, Marker reicht von y=1 bis y=7

  // Basisfrequenz oben rechts
  char hzBuf[10];
  snprintf(hzBuf, sizeof(hzBuf), "%dHz", (int)(baseFrequency + 0.5f));
  printRight(0, hzBuf);

  if (modSelect == 2 || envViewActive) {
    // drawEnvelopeGraph(graphLeft, graphRight, 20, graphBottom);   // oben Platz für die Textzeile lassen
    drawLfoPreview(graphLeft, graphRight, 20, graphBottom, true);
    drawEnvelopeText();
  } else {
    // erst Wellenform, dann Textzeile, damit die Textzeile nicht von der Kurve überdeckt wird
    drawLfoPreview(graphLeft, graphRight, graphTop, graphBottom, false);
    // Textzeile mit Dauer der Perioden, nur wenn die Hüllkurve nicht angezeigt wird
    //char buf[8];
    //formatTime(buf, sizeof(buf), zoomWindow);
    //printRight(5, buf);                        // Zeile 4, rechts unter der Kopfzeile
  }

    // Aktiver Speicherplatz als große Zahl ganz oben, mittig
    char buf[4];
    snprintf(buf, sizeof(buf), "%d", (int)activeSlot);

    int w = (int)strlen(buf) * 12;                     // 12 Pixel pro Zeichen bei Schriftgröße 2
    int x = (128 - w) / 2;
    oled.rect(x - 2, 0, x + w + 1, 16, OLED_CLEAR);    // schwarzer Hintergrund hinter der Zahl

    oled.setScale(2);
    oled.setCursor(x, 0);
    oled.print(buf);
    oled.setScale(1);

  // ------------------------------------------------------------
  // Aktuellen tatsächlichen Multiplikator anzeigen
  // ------------------------------------------------------------
  // float currentCombinedValue = lfo1ValueActual * lfo2ValueActual;

  drawBottomBar();

  oled.update();
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void setup() {
  
  if(LOGLEVEL > 0){
    Serial.begin(38400);
  }

  previousMillisLFO1 = millis();
  previousMillisLFO2 = millis();
  previousMillisEnv  = millis();

  // wave-output defaultmäßig as input, da Hochohmig schalten wegen dem knacks
  initAudio();
  pinMode(muxPinA, OUTPUT);
  pinMode(muxPinB, OUTPUT);
  pinMode(muxPinC, OUTPUT);
  
  // LED
  uint slice_num_led_green = pwm_gpio_to_slice_num(LEDLfo2);
  uint slice_num_led_red = pwm_gpio_to_slice_num(LEDLfo2);
  
  gpio_set_function(LEDLfo2, GPIO_FUNC_PWM);
  gpio_set_function(LEDLfo1, GPIO_FUNC_PWM);

  // Setze den PWM-Teilungsverhältnis
  pwm_set_clkdiv(slice_num_led_green, 128.f);
  pwm_set_clkdiv(slice_num_led_red, 128.f);

  
  pwm_set_enabled(slice_num_led_green, true);
  pwm_set_enabled(slice_num_led_red, true);

  
  pwm_set_wrap(slice_num_led_green, pwm_led);
  pwm_set_wrap(slice_num_led_red, pwm_led);

  
  pwm_set_chan_level(slice_num_led_green, pwm_gpio_to_channel(LEDLfo2), 0);
  pwm_set_chan_level(slice_num_led_red, pwm_gpio_to_channel(LEDLfo1), 0);

  // Spannungsregler auf 5V setzen, damit die PWM-Ausgänge nicht so rauscht
  pinMode(23, OUTPUT);
  digitalWrite(23, HIGH);
  
  // Normale IO's
  pinMode(LED_BUILTIN, OUTPUT);


  pinMode(LEDShift1, OUTPUT);
  pinMode(LEDSave, OUTPUT);

  pinMode(LEDFire1, OUTPUT);
  pinMode(LEDFire2, OUTPUT);
  pinMode(LEDFire3, OUTPUT);
  pinMode(LEDFire4, OUTPUT);



  pinMode(selectLFOPin, INPUT_PULLUP); 
  pinMode(shiftPin1, INPUT_PULLUP);  
  pinMode(shiftPin2, INPUT_PULLUP);
  pinMode(selectWaveFormPin, INPUT_PULLUP);  

  pinMode(firePin1, INPUT_PULLUP); 
  pinMode(firePin2, INPUT_PULLUP); 
  pinMode(firePin3, INPUT_PULLUP); 
  pinMode(firePin4, INPUT_PULLUP); 

  // Bounce-Objekte initialisieren

  selectLFO.attach(selectLFOPin);
  selectLFO.interval(50);

  selectWaveForm.attach(selectWaveFormPin);
  selectWaveForm.interval(50);

  shift1.attach(shiftPin1); // Shift / Env / Bank
  shift1.interval(50);  // Entprellintervall in Millisekunden (50 ms)

  shift2.attach(shiftPin2); // Save
  shift2.interval(50);  

  fire1.attach(firePin1);
  fire1.interval(10);  

  fire2.attach(firePin2);
  fire2.interval(10);  

  fire3.attach(firePin3);
  fire3.interval(10);  

  fire4.attach(firePin4);
  fire4.interval(10);

  // Ausgangsstellung der Potis merken, damit sie beim Start nicht als "bewegt" gelten
  // Potis einschwingen lassen, Referenzen aus den gefilterten Werten holen
  for (int i = 0; i < 10; i++) { updatePotis(); delay(2); }
  valPotiPitchBak   = valPotiPitch;
  valPotiFreqLFOBak = valPotiFreqLFO;
  valPotiAmpLFOBak  = valPotiAmpLFO;
  oledPotiPitchBak   = valPotiPitch;
  oledPotiFreqLFOBak = valPotiFreqLFO;
  oledPotiAmpLFOBak  = valPotiAmpLFO;
  /*
  valPotiPitchBak   = readMux(freqPotPin);
  valPotiFreqLFOBak = readMux(lfoFreqPotPin);
  valPotiAmpLFOBak  = readMux(lfoAmpPotPin);
  */
  
  
  // LittleFS initialisieren und mounten
  if (!LittleFS.begin()) {
      debug("LittleFS mount failed");
      coreReady = true;
      return;
  }

  // Speicherplatz 1 (Bank 1, Fire 1) laden und als aktuell markieren
  String _json1 = readSettings("fire1.json");
  JSON2values(_json1);
  setWaveFormSwitch();            // Wellenform-LEDs passend zum geladenen Preset
  setChangeState(0,0,0,0);        // Poti-Übernahme zurücksetzen, löst auch den ersten Display-Redraw aus

  bank = 1;
  bankBak = 1;
  actualFireButton = 1;
  actualFireButtonBak = 0;
  lastFireButtonPressed = 1;      // die LED von Fire 1 zeigt den aktuellen Speicherplatz
  activeSlot = 1; // Das Display zeigt den aktiven Speicherplatz an, der mit Fire 1 gespeichert wurde

  resetLFOParams();               // LFOs und Hüllkurve starten wie nach einem Fire-Druck bei Phase 0
  // requestDisplayUpdateNow();      // erstes Bild sofort zeichnen
  coreReady = true;
}

// Setup Core1
void setup1() {
  setup_display();                 // Wire, OLED-Init und Splash laufen jetzt auf Core 1
  while (!coreReady) delay(1);     // warten, bis setup() auf Core 0 fertig ist
}

// Loop Core0 //
void loop() {
  
  updateKeys();
  updatePotis();
  readSerial();

  ///////////////////////////// LFO1 ///////////////////////////
  if(modSelect == 0){
    
    if(lfo1WaveformChanged){
      
      switch (valLfoWaveformSwitch) {
        case 0:
          lfo1Waveform = SQUARE;
          break;
        case 1:
          lfo1Waveform = TRIANGLE;
          break;
        case 2:
          lfo1Waveform = SAWTOOTH;
          break;
      }
    }
    
    // Pitch
    if(potiPitchChanged){
      int freqLin = map(valPotiPitch, 4, 1023, minVal, maxVal );
      baseFrequency =  linearToLogarithmic(freqLin, minVal, maxVal);
      valPotiPitchBak = valPotiPitch;
    }
    // Frequenz
    if(potiFreqLFOChanged){
      lfo1Frequency = mapFloat(valPotiFreqLFO, 5, 1023, 0.5, 50);   // LFO-Frequenzbereich von 0.5 Hz bis 50 Hz
      valPotiFreqLFOBak = valPotiFreqLFO;
    }
    // Amount
    if(potiAmpLFOChanged){
      lfo1Amplitude = map(valPotiAmpLFO, 5, 1023, -100, 100);   // LFO-Amplitudenbereich von 0 bis 100, 50 Mitte
      valPotiAmpLFOBak = valPotiAmpLFO;
    }
  } else if(modSelect == 1){
    ///////////////////////////// LFO2 ///////////////////////////
    if(lfo1WaveformChanged){
      
      switch (valLfoWaveformSwitch) {
        case 0:
          lfo2Waveform = SQUARE;
          break;
        case 1:
          lfo2Waveform = TRIANGLE;
          break;
        case 2:
          lfo2Waveform = SAWTOOTH;
          break;
      }
    }

    // Pitch
    if(potiPitchChanged){
      int freqLin = map(valPotiPitch, 4, 1023, minVal, maxVal );
      baseFrequency = linearToLogarithmic(freqLin, minVal, maxVal);
      valPotiPitchBak = valPotiPitch;
    }
    // Frequenz
    if(potiFreqLFOChanged){
      lfo2Frequency = mapFloat(valPotiFreqLFO, 5, 1023, 0.1, 20);
      valPotiFreqLFOBak = valPotiFreqLFO;
    }
     // Amount
    if(potiAmpLFOChanged){
      lfo2Amplitude = map(valPotiAmpLFO, 5, 1023, -100, 100);
      valPotiAmpLFOBak = valPotiAmpLFO;
    }
  }  else if(modSelect == 2) {
    ///////////////////////////// Envelope für Speed LFO 1 und 2 ///////////////////////////
    if(lfo1WaveformChanged && lfoToggleState != 2){
      
      switch (valLfoWaveformSwitch) {
        case 0:
          lfo1Waveform = SQUARE;
          break;
        case 1:
          lfo1Waveform = TRIANGLE;
          break;
        case 2:
          lfo1Waveform = SAWTOOTH;
          break;
      }
    }
    
    // Tune-Poti = Tonhöhe, wie im normalen Modus
    if(potiPitchChanged){
      int freqLin = map(valPotiPitch, 4, 1023, minVal, maxVal );
      baseFrequency = linearToLogarithmic(freqLin, minVal, maxVal);
      valPotiPitchBak = valPotiPitch;
    }
    // Die Hüllkurve liegt jetzt fest auf Poti 4 und 5, siehe updateEnvPots()
  }
  ///////////////////////////// Oszillator ///////////////////////////
  if(modSelect == 3){
    if(lfo1WaveformChanged && outWaveform != valLfoWaveformSwitch){
      outWaveform = valLfoWaveformSwitch;
      requestDisplayUpdate();
    }
    if(potiPitchChanged){
      int freqLin = map(valPotiPitch, 4, 1023, minVal, maxVal );
      baseFrequency = linearToLogarithmic(freqLin, minVal, maxVal);
      valPotiPitchBak = valPotiPitch;
    }
    // Speed-Poti = Duty-Cycle, nur beim Rechteck
    if(potiFreqLFOChanged){
      if(outWaveform == SQUARE) duty = map(valPotiFreqLFO, 5, 1023, 5, 50);
      valPotiFreqLFOBak = valPotiFreqLFO;   // merken, damit später nichts springt
    }
  }
  // beide Shift-Tasten zugleich gedrückt, Reset LFO2 Werte
  if(shiftState == 3){
    bool changed = (lfo2Amplitude != 0 || envelopeAmplitude != 0);
    lfo2Amplitude = 0;
    envelopeAmplitude = 0;
    resetShiftState();
    if (changed) requestDisplayUpdate();   // erst nach dem Ändern der Werte
  }

   // Modulierte Frequenz berechnen

  envelope = calculateEnvelope(envelopeDuration,envelopeAmplitude);
  lfo1ValueActual = calculateLFOWave1(lfo1Frequency * (envelope), lfo1Amplitude);
  lfo2ValueActual = calculateLFOWave2(getLfo2Frequency() * (envelope), lfo2Amplitude);
   
  float newModulatedFrequency = 0;
  if(lfo1ValueActual == -100){
    newModulatedFrequency = lfo1ValueActual;
  }else{
    newModulatedFrequency = baseFrequency * lfo1ValueActual * lfo2ValueActual;
  }

  // Betriebsanzeige
  blink(50);
  // für den Punkt auf dem Display
  liveModFreq = newModulatedFrequency;
  // Create Tone
  playSound(newModulatedFrequency);
  // Control LED's updaten
  updateLEDs();

  // Überwachung und Debugprits
  //  if(chkLoop(200)){
  //    debug(String(valPotiFreqLFO) + " " + String(lfo1Frequency, 2));
  //  }
}

//////////Loop CORE 1 /////////////

void loop1() {
  updateDisplay();
  delay(2);
}