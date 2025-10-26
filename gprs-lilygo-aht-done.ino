#define TINY_GSM_MODEM_SIM800
#include <TinyGsmClient.h>
#include <ThingSpeak.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>  // AHT sensor library

#define SerialMon Serial

// Modem Pins
#define MODEM_RST         5
#define MODEM_PWRKEY      4
#define MODEM_POWER_ON    23
#define MODEM_TX          27
#define MODEM_RX          26

// AHT Pins (Updated to match your working code)
#define CLK            22  // ESP32 RX ← PMS TX
#define SDA            21  // ESP32 TX → PMS RX

// MTN Rwanda APN
const char apn[]  = "internet";
const char user[] = "";
const char pass[] = "";

// ThingSpeak
const char* thingSpeakServer = "api.thingspeak.com";
unsigned long myChannelNumber =  2486375;
const char* myWriteAPIKey = "1OAT065C2TAFHEPZ";

// Timing
unsigned long lastTime = 0;
const unsigned long postingInterval = 30000L;

// Hardware Serial for SIM800L
HardwareSerial SerialAT(1);

TinyGsm modem(SerialAT);
TinyGsmClient client(modem);

// AHT Sensor object
Adafruit_AHTX0 aht;

void setup() {
  SerialMon.begin(115200);
  delay(1000);

  // Initialize modem pins
  pinMode(MODEM_PWRKEY, OUTPUT);
  pinMode(MODEM_POWER_ON, OUTPUT);
  pinMode(MODEM_RST, OUTPUT);

  // Power cycle modem
  digitalWrite(MODEM_POWER_ON, HIGH);
  digitalWrite(MODEM_RST, HIGH);
  delay(100);
  
  digitalWrite(MODEM_PWRKEY, LOW);
  delay(1000);
  digitalWrite(MODEM_PWRKEY, HIGH);
  delay(2000);

  // Start SIM800L
  SerialAT.begin(9600, SERIAL_8N1, MODEM_RX, MODEM_TX);
  delay(3000);

  SerialMon.println("Initializing modem...");
  modem.restart();
  modem.init();

  // Network
  SerialMon.println("Waiting for network...");
  if (!modem.waitForNetwork(60000)) {
    SerialMon.println("Network failed!");
    while(1);
  }
  SerialMon.println("Network connected");
  SerialMon.print("Signal quality: ");
  SerialMon.println(modem.getSignalQuality());

  // GPRS connection
  SerialMon.print("Connecting to ");
  SerialMon.print(apn);
  if (!modem.gprsConnect(apn, user, pass)) {
    SerialMon.println(" GPRS failed!");
    while(1);
  }
  SerialMon.println(" GPRS connected");

  // Initialize AHT20 sensor
  if (!aht.begin()) {
    SerialMon.println("Could not find AHT sensor!");
    while (1) delay(10);
  }
  SerialMon.println("AHT20 sensor initialized");

  ThingSpeak.begin(client);
}

void loop() {
  if (millis() - lastTime > postingInterval) {
    lastTime = millis();

    if (!modem.isGprsConnected()) {
      SerialMon.println("Reconnecting GPRS...");
      modem.gprsConnect(apn, user, pass);
      delay(5000);
    }

    // Read AHT sensor
    sensors_event_t humidity, temp;
    aht.getEvent(&humidity, &temp); // Read data into events

    float temperature = temp.temperature;
    float hum = humidity.relative_humidity;

    SerialMon.print("Temperature: ");
    SerialMon.print(temperature);
    SerialMon.print(" °C, Humidity: ");
    SerialMon.print(hum);
    SerialMon.println(" %");

    // Send to ThingSpeak
    ThingSpeak.setField(1, temperature);
    ThingSpeak.setField(2, hum);

    int status = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
    if (status == 200) {
      SerialMon.println("Data sent to ThingSpeak");
    } else {
      SerialMon.print("ThingSpeak error: ");
      SerialMon.println(status);
    }
  }

  modem.maintain();
}
