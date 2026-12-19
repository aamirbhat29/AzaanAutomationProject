#include "DFPlayerManager.h"
#include "config.h"
#include "CredentialStore.h"

HardwareSerial FPSerial(1); // UART1
DFRobotDFPlayerMini myDFPlayer;

static bool dfPlayerReady = false;
static int volumeLevel = DFPLAYER_VOLUME;

// Pulse ADKEY1 low, as the hardware expects after starting a track.
static void simulateButtonPress()
{
  pinMode(ADKEY1_PIN, OUTPUT);
  digitalWrite(ADKEY1_PIN, LOW);
  delay(100);
  digitalWrite(ADKEY1_PIN, HIGH);
  pinMode(ADKEY1_PIN, INPUT_PULLUP);
}

// De-duplication (play once per day) is handled by checkAndTriggerAzaan().
void playAzaan(int trackNumber)
{
  if (!dfPlayerReady)
  {
    Serial.printf("⚠ DFPlayer not initialized - trying anyway (track %d)\n", trackNumber);
  }
  Serial.printf("Playing track number: %d\n", trackNumber);
  myDFPlayer.play(trackNumber);
  simulateButtonPress();
}

void stopPlayback()
{
  Serial.println("Stopping playback");
  myDFPlayer.stop();
}

int getVolumeLevel()
{
  return volumeLevel;
}

void setVolumeLevel(int vol)
{
  volumeLevel = constrain(vol, 0, 30);
  saveVolume(volumeLevel);
  myDFPlayer.volume(volumeLevel);
  Serial.printf("Volume set to %d/30\n", volumeLevel);
}

void setupDFPlayer()
{
  volumeLevel = getSavedVolume();
  FPSerial.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);
  Serial.println("Initializing DFPlayer Mini...");

  const int maxAttempts = 3;
  for (int attempt = 1; attempt <= maxAttempts; attempt++)
  {
    if (myDFPlayer.begin(FPSerial))
    {
      dfPlayerReady = true;
      Serial.printf("DFPlayer Mini detected. Volume %d/30\n", volumeLevel);
      myDFPlayer.volume(volumeLevel);
      myDFPlayer.EQ(DFPLAYER_EQ_NORMAL);
      return;
    }
    Serial.printf("Attempt %d to initialize DFPlayer Mini failed.\n", attempt);
    delay(1000);
  }

  Serial.println("Unable to initialize DFPlayer Mini after 3 attempts.");
}
