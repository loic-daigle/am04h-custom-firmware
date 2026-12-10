/*
  UnoSerprog - flashrom "serprog" SPI programmer for Arduino Uno (Arduino IDE sketch)

  Use with flashrom:
    flashrom -p serprog:dev=COM3:115200,spispeed=500k -r dump.bin

  Wiring (through a 5V <-> 3.3V level shifter for a 3.3V flash chip!):
    D10 -> CS   (flash pin 1)
    D12 <- MISO (flash pin 2, DO)
    D11 -> MOSI (flash pin 5, DI)
    D13 -> SCK  (flash pin 6)
    3.3V -> flash pins 3 (WP), 7 (HOLD), 8 (VCC)
    GND  -> flash pin 4
*/
#include <SPI.h>

#define BAUDRATE 115200
#define CS_PIN 10

// serprog protocol
#define S_ACK 0x06
#define S_NAK 0x15

#define S_CMD_NOP          0x00
#define S_CMD_Q_IFACE      0x01
#define S_CMD_Q_CMDMAP     0x02
#define S_CMD_Q_PGMNAME    0x03
#define S_CMD_Q_SERBUF     0x04
#define S_CMD_Q_BUSTYPE    0x05
#define S_CMD_SYNCNOP      0x10
#define S_CMD_S_BUSTYPE    0x12
#define S_CMD_O_SPIOP      0x13
#define S_CMD_S_SPI_FREQ   0x14
#define S_CMD_S_PIN_STATE  0x15

#define BUS_SPI 0x08

static uint32_t spiFreq = 500000UL;
static bool outputsOn = true;

static uint8_t rx() {
  while (!Serial.available()) {}
  return (uint8_t)Serial.read();
}

static uint32_t rx24() {
  uint32_t v = rx();
  v |= (uint32_t)rx() << 8;
  v |= (uint32_t)rx() << 16;
  return v;
}

static uint32_t rx32() {
  uint32_t v = rx24();
  v |= (uint32_t)rx() << 24;
  return v;
}

static void tx32(uint32_t v) {
  Serial.write((uint8_t)(v));
  Serial.write((uint8_t)(v >> 8));
  Serial.write((uint8_t)(v >> 16));
  Serial.write((uint8_t)(v >> 24));
}

static void setOutputs(bool on) {
  if (on) {
    digitalWrite(CS_PIN, HIGH);
    pinMode(CS_PIN, OUTPUT);
    SPI.begin();
  } else {
    SPI.end();
    pinMode(CS_PIN, INPUT);
    pinMode(11, INPUT);
    pinMode(13, INPUT);
  }
  outputsOn = on;
}

static void spiOp() {
  uint32_t slen = rx24();
  uint32_t rlen = rx24();

  SPI.beginTransaction(SPISettings(spiFreq, MSBFIRST, SPI_MODE0));
  digitalWrite(CS_PIN, LOW);
  for (uint32_t i = 0; i < slen; i++) {
    SPI.transfer(rx());
  }
  Serial.write(S_ACK);
  for (uint32_t i = 0; i < rlen; i++) {
    Serial.write(SPI.transfer(0x00));
  }
  digitalWrite(CS_PIN, HIGH);
  SPI.endTransaction();
}

void setup() {
  Serial.begin(BAUDRATE);
  setOutputs(true);
}

void loop() {
  uint8_t cmd = rx();
  switch (cmd) {
    case S_CMD_NOP:
      Serial.write(S_ACK);
      break;

    case S_CMD_Q_IFACE:
      Serial.write(S_ACK);
      Serial.write((uint8_t)0x01);
      Serial.write((uint8_t)0x00);
      break;

    case S_CMD_Q_CMDMAP: {
      uint8_t map[32] = {0};
      map[0] = 0x3F;  // 0x00..0x05
      map[2] = 0x3D;  // 0x10, 0x12, 0x13, 0x14, 0x15
      Serial.write(S_ACK);
      Serial.write(map, 32);
      break;
    }

    case S_CMD_Q_PGMNAME: {
      char name[16] = "UnoSerprog";
      Serial.write(S_ACK);
      Serial.write((const uint8_t *)name, 16);
      break;
    }

    case S_CMD_Q_SERBUF:
      Serial.write(S_ACK);
      Serial.write((uint8_t)64);
      Serial.write((uint8_t)0);
      break;

    case S_CMD_Q_BUSTYPE:
      Serial.write(S_ACK);
      Serial.write((uint8_t)BUS_SPI);
      break;

    case S_CMD_SYNCNOP:
      Serial.write(S_NAK);
      Serial.write(S_ACK);
      break;

    case S_CMD_S_BUSTYPE:
      Serial.write((rx() & BUS_SPI) ? S_ACK : S_NAK);
      break;

    case S_CMD_O_SPIOP:
      spiOp();
      break;

    case S_CMD_S_SPI_FREQ: {
      uint32_t f = rx32();
      if (f == 0) {
        Serial.write(S_NAK);
        break;
      }
      if (f > 8000000UL) f = 8000000UL;
      spiFreq = f;
      Serial.write(S_ACK);
      tx32(spiFreq);
      break;
    }

    case S_CMD_S_PIN_STATE:
      setOutputs(rx() != 0);
      Serial.write(S_ACK);
      break;

    default:
      Serial.write(S_NAK);
      break;
  }
}
