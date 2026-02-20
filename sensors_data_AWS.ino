/*
 * This ESP32 code is created by esp32io.com
 *
 * This ESP32 code is released in the public domain
 *
 * For more detail (instruction and wiring diagram), visit https://esp32io.com/tutorials/esp32-aws-iot
 */

#include "secrets.h"
#include <WiFiClientSecure.h>
#include <MQTTClient.h>
#include <ArduinoJson.h>
#include "WiFi.h"

// The MQTT topics that this device should publish/subscribe
#define AWS_IOT_PUBLISH_TOPIC "esp32/esp32-to-aws"
#define AWS_IOT_SUBSCRIBE_TOPIC "esp32/aws-to-esp32"

#define PUBLISH_INTERVAL 10000  // 10 seconds

WiFiClientSecure net = WiFiClientSecure();
MQTTClient client = MQTTClient(256);

unsigned long lastPublishTime = 0;
#define AOUT_PIN 39 // ESP32 pin GPIO39 that connects to AOUT pin of moisture sensor 
#define AO_PIN 36  // ESP32's pin GPIO36 connected to AO pin of the light sensor
#define LED_PIN 13  // ESP32 pin GPIO22 connected to LED
#define RELAY_PIN  23 // ESP32 pin GPIO16 that connects to relay
#define THRESHOLD 2500 // CHANGE YOUR THRESHOLD HERE
#include <OneWire.h>
#include <DallasTemperature.h>

#define SENSOR_PIN  16 // ESP32 pin GPIO16 connected to DS18B20 sensor's DATA pin

OneWire oneWire(SENSOR_PIN);
DallasTemperature DS18B20(&oneWire);

float tempC; // temperature in Celsius
float tempF; // temperature in Fahrenheit

  

void setup() {
  Serial.begin(9600);

  // set the ADC attenuation to 11 dB (up to ~3.3V input)
  analogSetAttenuation(ADC_11db);
  DS18B20.begin(); 
  // connect to wifi
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.println("ESP32 connecting to Wi-Fi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  pinMode(13, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);

  connectToAWS();
}

void loop() {
  client.loop();
  int value = analogRead(AOUT_PIN); // read the analog value from sensor

  Serial.print("Moisture value: ");
  Serial.println(value);

  if (value >= THRESHOLD) {
    Serial.print("The soil is DRY => turning ON the pump");
    digitalWrite(RELAY_PIN, HIGH);
  } else {
    Serial.print("The soil is WET => turning OFF the pump");
    digitalWrite(RELAY_PIN, LOW);
  }

  Serial.println(")");
 
  delay(100);
  DS18B20.requestTemperatures();       // send the command to get temperatures
  tempC = DS18B20.getTempCByIndex(0);  // read temperature in °C
  tempF = tempC * 9 / 5 + 32; // convert °C to °F
 
  
  Serial.print("Temperature: ");
  Serial.print(tempC);    // print the temperature in °C
  Serial.print("°C");
  Serial.print("  ~  ");  // separator between °C and °F
  Serial.print(tempF);    // print the temperature in °F
  Serial.println("°F");
  if (tempC <= 20) {
    Serial.println("COLD: Turn on HEATER");
  } else  if (tempC <= 30){
    Serial.println("Normal Temperature");
  } else
   {
    Serial.println(" Hot: Turn on HEATER");
  } 
  
  delay(100);
  int lightValue = analogRead(AO_PIN);

  Serial.print("The light value: ");
  Serial.println(lightValue);

  delay(100);
  // We'll have a few threshholds, qualitatively determined
  if (lightValue < 2500) {
    Serial.println(" => Bright");
      digitalWrite(LED_PIN, LOW);  // turn off LED
  } else  
   {
    Serial.println(" => Dark");
    digitalWrite(LED_PIN, HIGH);  // turn on LED
  } 

  delay(100);

  if (millis() - lastPublishTime > PUBLISH_INTERVAL) {
    sendToAWS();
    lastPublishTime = millis();
  }
  delay(1000);
}

void connectToAWS() {
  // Configure WiFiClientSecure to use the AWS IoT device credentials
  net.setCACert(AWS_CERT_CA);
  net.setCertificate(AWS_CERT_CRT);
  net.setPrivateKey(AWS_CERT_PRIVATE);

  // Connect to the MQTT broker on the AWS endpoint we defined earlier
  client.begin(AWS_IOT_ENDPOINT, 8883, net);

  // Create a handler for incoming messages
  client.onMessage(messageHandler);

  Serial.print("ESP32 connecting to AWS IOT");

  while (!client.connect(THINGNAME)) {
    Serial.print(".");
    delay(1000);
  }
  Serial.println();

  if (!client.connected()) {
    Serial.println("ESP32 - AWS IoT Timeout!");
    return;
  }

  // Subscribe to a topic, the incoming messages are processed by messageHandler() function
  client.subscribe(AWS_IOT_SUBSCRIBE_TOPIC);

  Serial.println("ESP32  - AWS IoT Connected!");
}

void sendToAWS() {
  StaticJsonDocument<200> message;
  message["timestamp"] = millis();
  message["moisture"] = analogRead(AOUT_PIN); // Or you can read data from other sensors
  message["temperature"] = tempF; 
  message["light"] = analogRead(AO_PIN);

  char messageBuffer[512];
  serializeJson(message, messageBuffer);  // print to client

  client.publish(AWS_IOT_PUBLISH_TOPIC, messageBuffer);

  Serial.println("sent:");
  Serial.print("- topic: ");
  Serial.println(AWS_IOT_PUBLISH_TOPIC);
  Serial.print("- payload:");
  Serial.println(messageBuffer);
}

void messageHandler(String &topic, String &payload) {
  Serial.println("received:");
  Serial.println("- topic: " + topic);
  Serial.println("- payload:");
  Serial.println(payload);

}