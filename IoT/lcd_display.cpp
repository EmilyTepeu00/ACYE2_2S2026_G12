#include "lcd_display.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

static LiquidCrystal_I2C lcd(0x27, 16, 2);

void lcd_init(){
    lcd.init();
    lcd.backlight();
    lcd.setCursor(0, 0);
    lcd.print("SmartEgg IOT");
    lcd.setCursor(0, 1);
    lcd.print("INICIANDO ...");
}

void lcd_mostrar(float temp, float num, bool sistemaEncendido, bool alarma, int espaciosDisponibles){
    lcd.setCursor(0, 0);
    // si el sistema fue apagado por el boton
    if(!sistemaEncendido){
        lcd.print("SISTEMA: APAGADO");
        lcd.setCursor(0, 1);
        lcd.print("Modo Stanby");
        return;
    }

    // Reglon de sensores
    lcd.print("Temperatura:");
    lcd.print(temp, 1);
    lcd.print("Humedad:");
    lcd.print(hum, 0);
    lcd.print("%:");

    // Reglon de estado y espacios
    lcd.setCursor(0, 1);
    if(alarma){
        lcd.print("ALARMA!!!");
    }else{
        lcd.print("Estado: OK");
    }

    lcd.print("Huevos: ");
    lcd.print(espaciosDisponibles);
    lcd.print(" ");
}