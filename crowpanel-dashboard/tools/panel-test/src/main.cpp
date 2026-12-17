// Panel smoke test for the CrowPanel 5.79" (792x272, two SSD1683).
// Checks: the whole frame shows, nothing odd at the seam between the two
// controllers (x = 396), text is not mirrored, and partial updates don't flash.
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <SPI.h>

constexpr int kPower = 7; // panel power rail, must be HIGH before SPI
constexpr int kSck = 12, kMosi = 11, kCs = 45, kDc = 46, kRst = 47, kBusy = 48;

GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> display(
    GxEPD2_579_GDEY0579T93(kCs, kDc, kRst, kBusy));

void setup() {
    Serial.begin(115200);
    delay(500);
    pinMode(kPower, OUTPUT);
    digitalWrite(kPower, HIGH);
    delay(10);
    SPI.begin(kSck, -1, kMosi, kCs);
    display.init(115200, true, 2, false);
    display.setRotation(0);
    Serial.printf("panel %d x %d\n", display.width(), display.height());

    display.setFullWindow();
    display.fillScreen(GxEPD_WHITE);
    display.drawRect(0, 0, display.width(), display.height(), GxEPD_BLACK);
    display.drawRect(2, 2, display.width() - 4, display.height() - 4, GxEPD_BLACK);
    display.drawFastVLine(396, 0, display.height(), GxEPD_BLACK);  // the seam
    for (int x = 380; x <= 412; x += 2) display.drawFastHLine(x, 136, 1, GxEPD_BLACK);
    display.setTextColor(GxEPD_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 8);    display.print("TL");
    display.setCursor(display.width() - 32, 8);  display.print("TR");
    display.setCursor(8, display.height() - 24); display.print("BL");
    display.setCursor(display.width() - 32, display.height() - 24); display.print("BR");
    display.setCursor(300, 60); display.print("seam at x=396 ->");
    display.display(false); // full refresh
    Serial.println("full refresh done");
    delay(5000);

    // Ten partial updates of a counter box that crosses the seam.
    for (int i = 1; i <= 10; i++) {
        display.setPartialWindow(336, 180, 120, 40);
        display.fillScreen(GxEPD_WHITE);
        display.setCursor(346, 192);
        display.printf("count %d", i);
        display.display(true);
        Serial.printf("partial %d\n", i);
        delay(1000);
    }
    display.hibernate();
    Serial.println("done");
}

void loop() {}
