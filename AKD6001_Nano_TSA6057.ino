// =========================================================================
// AKD 6001 Microprocessor Replacement - Arduino Nano V3.0 (ATmega328P)
// Synthesizer: Philips TSA6057 (I2C)
// Reference:   4.000 MHz XTAL (10 kHz step)
// Radio IF:    10.700 MHz (Hi-side LO: VCO = RF + 10.700 MHz)
// =========================================================================

#include <Wire.h>
#include <EEPROM.h>

// --- TSA6057 7-bit I2C Address ---
// Pin 12 (AS) LOW = 0x62 | Pin 12 (AS) HIGH = 0x63
const uint8_t TSA6057_ADDR = 0x62;

// --- Arduino Nano V3.0 Pin Assignments ---
const uint8_t PIN_PTT_IN    = 2;   // D2: Mic PTT Sense (Active LOW)
const uint8_t PIN_TX_EN     = 3;   // D3: TX Switch / PA Key Output
const uint8_t PIN_BTN_UP    = 4;   // D4: Tune Up Button (to GND)
const uint8_t PIN_BTN_DN    = 5;   // D5: Tune Down Button (to GND)
const uint8_t PIN_BTN_SHIFT = 6;   // D6: Repeater Shift Toggle (to GND)
const uint8_t PIN_TX_LED    = 13;  // D13: Nano Onboard LED (TX Indicator)
// Note: Hardware I2C is fixed on A4 (SDA) and A5 (SCL) on the Nano V3.0

// --- Frequency & Band Plan Constants (UK 6m FM) ---
const unsigned long XTAL_HZ           = 4000000UL;   // 4.000 MHz Reference Crystal
const unsigned long STEP_HZ           = 10000UL;     // 10 kHz channel step
const unsigned long IF_OFFSET_HZ      = 10700000UL;  // 10.700 MHz 1st IF
const unsigned long MIN_FREQ_HZ       = 50500000UL;  // 50.500 MHz
const unsigned long MAX_FREQ_HZ       = 51990000UL;  // 51.990 MHz
//const unsigned long DEFAULT_FREQ_HZ   = 51510000UL;  // 51.510 MHz (6m FM Calling)
const unsigned long DEFAULT_FREQ_HZ   = 50650000UL;  // 50.650 MHz (6m AX25)
const long          REPEATER_SHIFT_HZ = -600000L;    // -600 kHz UK 6m repeater split

// --- EEPROM Storage Settings ---
const int EEPROM_MAGIC_ADDR = 0;
const int EEPROM_FREQ_ADDR  = 4;
const uint8_t EEPROM_MAGIC  = 0xA6; // Signature byte to check valid saved data

unsigned long currentFreqHz = DEFAULT_FREQ_HZ;
bool isTransmitting  = false;
bool repeaterShiftOn = false;
unsigned long lastTuneMillis = 0;
bool eepromDirty = false;

void setup() {
  Serial.begin(115200);
  
  // Initialize Hardware I2C on A4 (SDA) and A5 (SCL)
  Wire.begin();
  Wire.setClock(100000UL); // Standard 100 kHz I2C clock for reliable noise immunity

  // Configure Nano Digital Pins
  pinMode(PIN_PTT_IN, INPUT_PULLUP);
  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DN, INPUT_PULLUP);
  pinMode(PIN_BTN_SHIFT, INPUT_PULLUP);

  pinMode(PIN_TX_EN, OUTPUT);
  digitalWrite(PIN_TX_EN, LOW);

  pinMode(PIN_TX_LED, OUTPUT);
  digitalWrite(PIN_TX_LED, LOW);

  // Restore last saved frequency from Nano EEPROM
  // loadFrequencyFromEEPROM();
  currentFreqHz = DEFAULT_FREQ_HZ;

  // Program TSA6057 for initial RX frequency
  setTSA6057Frequency(currentFreqHz, false);
}

void loop() {
  // 1. Monitor PTT Line (Active LOW)
  bool pttPressed = (digitalRead(PIN_PTT_IN) == LOW);
  if (pttPressed != isTransmitting) {

    
      Serial.println(F("TX line change seen."));

    isTransmitting = pttPressed;
    if (isTransmitting) {
      unsigned long txFreq = currentFreqHz + (repeaterShiftOn ? REPEATER_SHIFT_HZ : 0L);
      setTSA6057Frequency(txFreq, true);
      delay(15); // Allow VCO loop filter to settle before keying RF PA
      digitalWrite(PIN_TX_EN, HIGH);
      digitalWrite(PIN_TX_LED, HIGH);

      Serial.println(F("In TX mode."));
    } else {
      digitalWrite(PIN_TX_EN, LOW);
      digitalWrite(PIN_TX_LED, LOW);
      setTSA6057Frequency(currentFreqHz, false);

      Serial.println(F("In RX mode."));
    }
  }


/*

  // 2. Front-Panel Controls (Active only during Receive)
  if (!isTransmitting) {
    // Tune Up (D4)
    if (digitalRead(PIN_BTN_UP) == LOW) {
      currentFreqHz += STEP_HZ;
      if (currentFreqHz > MAX_FREQ_HZ) currentFreqHz = MIN_FREQ_HZ;
      setTSA6057Frequency(currentFreqHz, false);
      markFrequencyChanged();
      delay(180);
    }

    // Tune Down (D5)
    if (digitalRead(PIN_BTN_DN) == LOW) {
      currentFreqHz -= STEP_HZ;
      if (currentFreqHz < MIN_FREQ_HZ) currentFreqHz = MAX_FREQ_HZ;
      setTSA6057Frequency(currentFreqHz, false);
      markFrequencyChanged();
      delay(180);
    }

    // Toggle -600 kHz Repeater Shift (D6)
    if (digitalRead(PIN_BTN_SHIFT) == LOW) {
      repeaterShiftOn = !repeaterShiftOn;
      Serial.print(F("Repeater Shift (-600 kHz): "));
      Serial.println(repeaterShiftOn ? F("ON") : F("OFF"));
      delay(250);
    }

    // Save frequency to Nano EEPROM 3 seconds after tuning stops
    if (eepromDirty && (millis() - lastTuneMillis > 3000UL)) {
      EEPROM.put(EEPROM_FREQ_ADDR, currentFreqHz);
      eepromDirty = false;
      Serial.println(F("Saved frequency to Nano EEPROM."));
    }
  }
*/


}

// =========================================================================
// TSA6057 Register Packing & I2C Transmission
// =========================================================================
void setTSA6057Frequency(unsigned long targetFreqHz, bool txMode) {
  unsigned long vcoFreqHz;
  uint8_t bitBS;

  if (txMode) {
    vcoFreqHz = targetFreqHz;                // TX: Direct carrier frequency
    bitBS = 0x04;                               // Set the BS bit to switch in the extra 4p7 in the VCO for lower freq
  } else {
    vcoFreqHz = targetFreqHz + IF_OFFSET_HZ; // RX: Hi-side LO (+10.700 MHz)
    bitBS = 0x00;
  }


  // N = VCO Frequency / 10 kHz step
  uint32_t N = vcoFreqHz / STEP_HZ;

  // DB0: [S6..S0, CP=1]
  uint8_t db0 = ((N & 0x7F) << 1) | 0x01; 

  // DB1: [S14..S7]
  uint8_t db1 = (N >> 7)  & 0xFF;

  // DB2: [REF1=0, REF2=1 (10 kHz @ 4 MHz), FM=1, OPAMP=0, BS=1, S16, S15]
  uint8_t db2 = 0x40 | 0x20 | bitBS ;  // ignore thge S16/S15, as we will never use them in this applocation| ((N >> 15) & 0x03);

  // DB3: Test byte (always 0x00)
  uint8_t db3 = 0x00;

  Wire.beginTransmission(0x62);  //TSA6057_ADDR);
  Wire.write(0x03); // Subaddress 0x03 send all 4 data bytes
  Wire.write(db3);
  Wire.write(db0);
  Wire.write(db1);
  Wire.write(db2);
  uint8_t status = Wire.endTransmission();

  Serial.print(txMode ? F("TX ") : F("RX "));
  Serial.print(targetFreqHz / 1000.0, 1);
  Serial.print(F(" kHz | VCO: "));
  Serial.print(vcoFreqHz / 1000.0, 1);
  Serial.print(F(" kHz | N: "));
  Serial.print(N);
  Serial.print(F(" | I2C: "));
  Serial.print(db3, HEX);
  Serial.print('-');
  Serial.print(db0, HEX);
  Serial.print('-');
  Serial.print(db1, HEX);
  Serial.print('-');
  Serial.print(db2, HEX);
  Serial.print(' ');
  Serial.println(status == 0 ? F("ACK") : F("ERR"));
}

void markFrequencyChanged() {
  lastTuneMillis = millis();
  eepromDirty = true;
}

void loadFrequencyFromEEPROM() {
  if (EEPROM.read(EEPROM_MAGIC_ADDR) == EEPROM_MAGIC) {
    unsigned long savedFreq = 0;
    EEPROM.get(EEPROM_FREQ_ADDR, savedFreq);
    if (savedFreq >= MIN_FREQ_HZ && savedFreq <= MAX_FREQ_HZ) {
      currentFreqHz = savedFreq;
      return;
    }
  }
  // Initialize EEPROM on first boot
  EEPROM.write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC);
  EEPROM.put(EEPROM_FREQ_ADDR, DEFAULT_FREQ_HZ);
  currentFreqHz = DEFAULT_FREQ_HZ;
}
