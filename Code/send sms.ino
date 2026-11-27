void sendSMS(int co2)
{
  Serial.println("CO2 limit exceeded.");
  Serial.println("Sending SMS...");

  // Set SMS text mode
  simSerial.println("AT+CMGF=1");

  delay(1000);

  // Select phone number
  simSerial.print("AT+CMGS=\"");
  simSerial.print(PHONE_NUMBER);
  simSerial.println("\"");

  delay(1000);

  // Message
  simSerial.print("CO2 ALERT! ");
  simSerial.print("CO2 level has exceeded ");
  simSerial.print(SMS_LIMIT);
  simSerial.print(" ppm. Current CO2: ");
  simSerial.print(co2);
  simSerial.println(" ppm.");

  // CTRL+Z
  simSerial.write(26);

  delay(5000);

  Serial.println("SMS command completed.");
}
