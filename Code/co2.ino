int readCO2()
{
  byte response[9];

  while (co2Serial.available())
  {
    co2Serial.read();
  }

  co2Serial.write(co2Command, 9);

  delay(200);

  if (co2Serial.available() >= 9)
  {
    co2Serial.readBytes(response, 9);

    if (response[0] == 0xFF &&
        response[1] == 0x86)
    {
      int co2 =
        (response[2] * 256) +
        response[3];

      return co2;
    }
  }

  return -1;
}