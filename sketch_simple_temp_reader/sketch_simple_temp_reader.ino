#include <DHT.h>

// Pin where DHT11 is connected
#define DHTPIN 19

// Define sensor type
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("ESP32-C6 DHT11 Temperature Logger Starting...");
  
  dht.begin();
}

void loop() {
  delay(2000);  // DHT11 requires ~2s between readings

  float humidity = dht.readHumidity();
  float temperatureC = dht.readTemperature();  // Celsius

  if (isnan(humidity) || isnan(temperatureC)) {
    Serial.println("Failed to read from DHT sensor!");
    return;
  }

  Serial.print("Temperature: ");
  Serial.print(temperatureC);
  Serial.print(" °C  |  Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");
}