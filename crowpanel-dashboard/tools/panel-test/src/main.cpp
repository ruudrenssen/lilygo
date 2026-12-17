// Panel test for the CrowPanel 5.79" (792x272, two SSD1683): which way of
// updating without a black flash works on this panel?
//
// 1. A full refresh draws a frame and the line where the two controllers meet.
// 2. Then four flash-free (partial) updates, each with its own way of starting
//    the update, each adding a labelled box in its own spot:
//      A  GxEPD2's own partial update (Display Update Control 2 = 0xFF)
//      B  Elecrow's demo sequence (0xDC), with GxEPD2's cascade setting
//      C  Elecrow's sequence (0xDC) without touching 0x21 / 0x3C
//      D  Elecrow's "fast" update (0xC7)
// The serial log shows how long each update kept the panel busy. One that
// takes a few milliseconds did nothing.
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <SPI.h>

constexpr int kPower = 7; // panel power rail, must be HIGH before SPI
constexpr int kSck = 12, kMosi = 11, kCs = 45, kDc = 46, kRst = 47, kBusy = 48;

// GxEPD2's driver with alternative ways to start the update. GxEPD2_BW calls
// epd2.refresh() on this type, so `mode` picks the sequence.
class CrowEPD : public GxEPD2_579_GDEY0579T93 {
public:
    using GxEPD2_579_GDEY0579T93::GxEPD2_579_GDEY0579T93;
    char mode = 'A';

    void refresh(bool partial) {
        if (!partial || mode == 'A') return GxEPD2_579_GDEY0579T93::refresh(partial);
        fullRamArea();
        if (mode == 'B') {
            _writeCommand(0x3C); _writeData(0x80);              // border: VCOM
            _writeCommand(0x21); _writeData(0x00); _writeData(0x10); // compare RAMs, cascade
        }
        _writeCommand(0x22);
        _writeData(mode == 'D' ? 0xC7 : 0xDC);
        _writeCommand(0x20);
        const uint32_t t = millis();
        _waitWhileBusy("custom refresh", 1500);
        Serial.printf("mode %c: busy %u ms\n", mode, (unsigned)(millis() - t));
    }
    // refresh() is virtual in GxEPD2: the driver's refresh(true) calls this one,
    // so mode A must go straight to the driver's own here (no loop).
    void refresh(int16_t x, int16_t y, int16_t w, int16_t h) {
        if (mode == 'A') return GxEPD2_579_GDEY0579T93::refresh(x, y, w, h);
        refresh(true);
    }

private:
    // Whole RAM on both controllers, as the driver sets it before an update.
    void area(uint8_t target, uint8_t entry) {
        const uint16_t w = WIDTH / 2, h = HEIGHT;
        _writeCommand(0x11 | target); _writeData(entry);
        if (entry == 0x03) { // x increment (slave)
            _writeCommand(0x44 | target); _writeData(0); _writeData((w - 1) / 8);
            _writeCommand(0x45 | target); _writeData(0); _writeData(0); _writeData((h - 1) % 256); _writeData((h - 1) / 256);
            _writeCommand(0x4e | target); _writeData(0);
        } else {             // x decrement (master)
            _writeCommand(0x44 | target); _writeData((w - 1) / 8); _writeData(0);
            _writeCommand(0x45 | target); _writeData(0); _writeData(0); _writeData((h - 1) % 256); _writeData((h - 1) / 256);
            _writeCommand(0x4e | target); _writeData((w - 1) / 8);
        }
        _writeCommand(0x4f | target); _writeData(0); _writeData(0);
    }
    void fullRamArea() { area(0x80, 0x03); area(0x00, 0x02); }
};

GxEPD2_BW<CrowEPD, CrowEPD::HEIGHT> display(CrowEPD(kCs, kDc, kRst, kBusy));

void label(int x, int y, const char *s) {
    display.fillRect(x, y, 170, 44, GxEPD_BLACK);
    display.setTextColor(GxEPD_WHITE);
    display.setTextSize(2);
    display.setCursor(x + 10, y + 14);
    display.print(s);
}

void setup() {
    Serial.begin(115200);
    delay(1500); // time to open the serial monitor
    pinMode(kPower, OUTPUT);
    digitalWrite(kPower, HIGH);
    delay(10);
    SPI.begin(kSck, -1, kMosi, kCs);
    display.init(115200, true, 2, false); // 115200: the driver logs its busy times
    display.setRotation(0);
    Serial.printf("panel %d x %d\n", display.width(), display.height());

    display.setFullWindow();
    display.fillScreen(GxEPD_WHITE);
    display.drawRect(0, 0, display.width(), display.height(), GxEPD_BLACK);
    display.drawFastVLine(396, 0, display.height(), GxEPD_BLACK); // the seam
    display.setTextColor(GxEPD_BLACK);
    display.setTextSize(2);
    display.setCursor(12, 12);
    display.print("1 full refresh");
    display.display(false);
    Serial.println("full refresh done");
    delay(3000);

    // Each mode adds its box to the whole screen and updates without a flash.
    const struct { char mode; int x, y; const char *text; } steps[] = {
        {'A', 30, 70, "A gxepd2"}, {'B', 230, 160, "B 0xDC+21"}, {'C', 430, 70, "C 0xDC"}, {'D', 600, 160, "D 0xC7"}};
    for (const auto &s : steps) {
        display.epd2.mode = s.mode;
        label(s.x, s.y, s.text);
        const uint32_t t = millis();
        display.display(true);
        Serial.printf("step %c done in %u ms\n", s.mode, (unsigned)(millis() - t));
        delay(3000);
    }
    display.powerOff();
    Serial.println("done: which boxes A B C D are on the screen?");
}

void loop() {}
