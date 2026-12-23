#include "LCDManager.h"
#include <LiquidCrystal_I2C.h>
#include <Wire.h>
#include "TimeManager.h"
#include <Arduino.h>
#include "AzaanTimes.h"
#include "ConfigPortal.h"
#include "BleManager.h"
#include "config.h"

LiquidCrystal_I2C lcd(0x27, 16, 2);

// Custom character: crescent moon, marks tomorrow's prayer times
static const uint8_t MOON_CHAR = 1;
static uint8_t moonGlyph[8] = {
    0b00111,
    0b01110,
    0b11100,
    0b11100,
    0b11100,
    0b01110,
    0b00111,
    0b00000,
};

// Display state tracking
unsigned long lastRow1Update = 0;
unsigned long lastRow2Update = 0;
int row1Phase = 0; // 0 = time, 1 = DHT
int row2Phase = 0; // index into the upcoming-prayers rotation

// Latest DHT values (dhtValid = false until a good reading / after sensor failure)
float currentTemp = 0.0;
float currentHumidity = 0.0;
bool dhtValid = false;

void initializeLCD()
{
  Wire.begin(21, 22);
  lcd.begin(16, 2);
  lcd.backlight();
  lcd.createChar(MOON_CHAR, moonGlyph);
  lcd.clear();
}

void displayMessage(String message)
{
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(message);
}

// Update DHT values (called from main loop)
void updateDHTValues(float temp, float hum)
{
  currentTemp = temp;
  currentHumidity = hum;
  dhtValid = true;
}

void clearDHTValues()
{
  dhtValid = false;
}

// Convert 24-hour to 12-hour format
String convertTo12Hour(String time24)
{
  if (time24.length() < 5)
    return time24;

  int hour = time24.substring(0, 2).toInt();
  String minute = time24.substring(3, 5);
  String period = "AM";

  if (hour >= 12)
  {
    period = "PM";
    if (hour > 12)
    {
      hour -= 12;
    }
  }
  else if (hour == 0)
  {
    hour = 12;
  }

  // Format with space before AM/PM
  String time12Hour = String(hour) + ":" + minute + " " + period;
  return time12Hour;
}

// Update Row 1 (Time / DHT alternating)
void updateRow1(String currentTime)
{
  unsigned long currentMillis = millis();

  // Switch phase every 10 seconds (was 5)
  if (currentMillis - lastRow1Update >= 10000)
  {
    lastRow1Update = currentMillis;
    row1Phase = (row1Phase + 1) % 2;

    lcd.setCursor(0, 0);
    lcd.print("                "); // Clear row
    lcd.setCursor(0, 0);

    if (row1Phase == 0)
    {
      // Show time
      String time12Hour = convertTo12Hour(currentTime);
      lcd.print("Time: ");
      lcd.print(time12Hour);
    }
    else
    {
      // Show DHT with 1 decimal and degree symbol
      if (!dhtValid)
      {
        lcd.print("T:--.-");
        lcd.print((char)223);
        lcd.print("C H:--%");
        return;
      }
      lcd.print("T:");
      lcd.print(currentTemp, 1);
      lcd.print((char)223); // Degree symbol
      lcd.print("C H:");
      lcd.print(currentHumidity, 0); // No decimal for humidity
      lcd.print("%");
    }
  }
}

// Update Row 2: rotate through the next 5 prayers (continuing into tomorrow).
// Today's prayers are marked with an arrow, tomorrow's with a moon icon.
void updateRow2()
{
  // Bluetooth pairing: show the PIN right away and keep it up until pairing ends
  static bool showingPin = false;
  bool blePairing = isBlePairing();
  unsigned long currentMillis = millis();
  if (blePairing != showingPin)
  {
    showingPin = blePairing;
    lastRow2Update = currentMillis - LCD_PRAYER_ROTATE_MS; // redraw now
  }
  if (currentMillis - lastRow2Update < LCD_PRAYER_ROTATE_MS)
  {
    return;
  }
  lastRow2Update = currentMillis;

  String text;
  uint8_t marker;

  if (blePairing)
  {
    char pin[17];
    snprintf(pin, sizeof(pin), "BT PIN: %06lu", (unsigned long)getBlePin());
    marker = ' ';
    text = pin;
  }
  else if (isConfigPortalActive())
  {
    // Setup hotspot open: show its name instead of prayers
    marker = ' ';
    text = String("AP:") + PORTAL_AP_NAME;
  }
  else
  {
    UpcomingPrayer upcoming[NUM_PRAYERS];
    getUpcomingPrayers(upcoming);

    // Restart the rotation at the next prayer whenever the next prayer changes
    static String lastFirst = "";
    String first = String(upcoming[0].name) + (upcoming[0].tomorrow ? "+" : "");
    if (first != lastFirst)
    {
      lastFirst = first;
      row2Phase = 0;
    }

    const UpcomingPrayer &p = upcoming[row2Phase];
    row2Phase = (row2Phase + 1) % NUM_PRAYERS;

    marker = p.tomorrow ? MOON_CHAR : 126; // 126 = arrow in the LCD's font
    text = String(p.name) + " " + convertTo12Hour(p.time);
    if (text.length() > 14) // e.g. "Magrib 12:05 PM" -> drop the space before AM/PM
    {
      text.replace(" AM", "AM");
      text.replace(" PM", "PM");
    }
  }

  // Overwrite the whole row (no clear) to avoid flicker
  String line = " " + text;
  while (line.length() < 15)
  {
    line += ' ';
  }
  lcd.setCursor(0, 1);
  lcd.write(marker);
  lcd.print(line.substring(0, 15));
}

// Main display function (called from loop)
void displayTime(String currentTime)
{
  updateRow1(currentTime);
  updateRow2();
}