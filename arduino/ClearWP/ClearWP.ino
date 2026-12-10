/*
  ClearWP - read and clear the block-protect bits of a SPI NOR flash (BY25Q16BS etc.)
  Same wiring as UnoSerprog (through the 3.3 V level shifter):
    D10 -> CS (1), D12 <- DO (2), D11 -> DI (5), D13 -> SCK (6), 3.3V -> WP (3), HOLD (7), VCC (8), GND -> 4

  Open Serial Monitor at 115200 baud. It prints the status registers, clears them, prints them again.
  Afterwards, upload UnoSerprog.ino again to use flashrom.
*/
#include <SPI.h>
#define CS 10

uint8_t cmd1(uint8_t c) {
  digitalWrite(CS, LOW);
  SPI.transfer(c);
  uint8_t v = SPI.transfer(0);
  digitalWrite(CS, HIGH);
  return v;
}

void cmd0(uint8_t c) {
  digitalWrite(CS, LOW);
  SPI.transfer(c);
  digitalWrite(CS, HIGH);
}

void waitBusy() {
  unsigned long t = millis();
  while ((cmd1(0x05) & 0x01) && millis() - t < 2000) {}
}

void printStatus(const char *label) {
  uint8_t s1 = cmd1(0x05);  // status register 1: BP0-BP4 = bits 2..6, SRP0 = bit 7
  uint8_t s2 = cmd1(0x35);  // status register 2: CMP = bit 6, QE = bit 1
  Serial.print(label);
  Serial.print("  SR1=0x");
  Serial.print(s1, HEX);
  Serial.print("  SR2=0x");
  Serial.println(s2, HEX);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  digitalWrite(CS, HIGH);
  SPI.begin();
  SPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE0));
  delay(500);

  digitalWrite(CS, LOW);
  SPI.transfer(0x9F);
  uint8_t m = SPI.transfer(0), t = SPI.transfer(0), c = SPI.transfer(0);
  digitalWrite(CS, HIGH);
  Serial.print("JEDEC ID: ");
  Serial.print(m, HEX); Serial.print(" "); Serial.print(t, HEX); Serial.print(" "); Serial.println(c, HEX);

  printStatus("Before:");

  // Clear SR1 and SR2 together (01h with two data bytes), keeping QE as it was
  uint8_t qe = cmd1(0x35) & 0x02;
  cmd0(0x06);                       // write enable
  digitalWrite(CS, LOW);
  SPI.transfer(0x01);
  SPI.transfer(0x00);               // SR1: no block protection
  SPI.transfer(qe);                 // SR2: CMP=0, keep QE
  digitalWrite(CS, HIGH);
  waitBusy();

  // Some chips only take SR2 through 31h
  cmd0(0x06);
  digitalWrite(CS, LOW);
  SPI.transfer(0x31);
  SPI.transfer(qe);
  digitalWrite(CS, HIGH);
  waitBusy();

  printStatus("After: ");
  uint8_t s1 = cmd1(0x05);
  if ((s1 & 0x7C) == 0) Serial.println("OK: block protection is off. Upload UnoSerprog again and rerun flashrom.");
  else Serial.println("Protection still set: check that WP (pin 3) is at 3.3V.");
}

void loop() {}
