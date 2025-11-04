#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>
#include <hcsr04.h>
#include <LiquidCrystal_I2C.h>

// Piny
#define LED_PIN 6
#define PWM_LED_PIN 5
#define ENCODER_PIN_A 2
#define ENCODER_PIN_B 3
#define ENCODER_BUTTON 4
#define TRIG_PIN 12
#define ECHO_PIN 13

// Inicjalizacje
#define NUMPIXELS 8
Adafruit_NeoPixel pixels(NUMPIXELS, LED_PIN, NEO_GRB + NEO_KHZ800);
HCSR04 hcsr04(TRIG_PIN, ECHO_PIN, 20, 4000);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Zmienne systemu
int indeksMenu = 0;
bool wPodmenu = false;
int jasnosc = 128;
int wybranyPiksel = 0;
int aktualnyIndeksKoloru = 1;
int aktualneNasycenie = 255;
uint32_t wybranyKolor = pixels.Color(150, 0, 0);
int trybAnimacji = 0;
float odleglosc = 0;
bool trybAuto = true;

// Zmienne enkodera
bool ostatniStanPrzycisku = HIGH;
unsigned long ostatnieDebounce = 0;
const unsigned long opoznienieDebounce = 50;
int ostatniCLK = HIGH;
int ostatniDT = HIGH;

// Zmienne PWM i timing
int jasnoscPWMLED = 128;
int adresEEPROM = 0;
unsigned long ostatnieOdswiezenie = 0;
unsigned long ostatniCzasAnimacji = 0;
unsigned long ostatnieSprawdzenieOdleglosci = 0;
unsigned long ostatnieOdswiezeniePWM = 0;

// Flagi optymalizacyjne  
bool lcdWymagaAktualizacji = true;

// Menu
const char* pozycjeMenu[] = {
  "Jasnosc LED",
  "Wybor piksela", 
  "Kolor piksela",
  "Nasycenie",
  "Animacje",
  "Zapal wszystkie",
  "RESET/CLEAR"
};
const int rozmiarMenu = 7;

// Kolory i nazwy
uint32_t colors[] = {
  pixels.Color(0, 0, 0),       // 0: CZARNY
  pixels.Color(150, 0, 0),     // 1: Czerwony
  pixels.Color(0, 150, 0),     // 2: Zielony
  pixels.Color(0, 0, 150),     // 3: Niebieski
  pixels.Color(150, 150, 0),   // 4: Zolty
  pixels.Color(150, 0, 150),   // 5: Magenta
  pixels.Color(0, 150, 150),   // 6: Cyan
  pixels.Color(150, 150, 150), // 7: Bialy
  pixels.Color(150, 75, 0)     // 8: Pomaranczowy
};

const char* nazwyKolorow[] = {
  "CZARNY", "Czerwony", "Zielony", "Niebieski",
  "Zolty", "Magenta", "Cyan", "Bialy", "Pomaranczowy"
};
const int liczbaKolorow = 9;

// EEPROM
struct StanSystemu {
  int jasnosc;
  int jasnoscPWMLED;
  int wybranyPiksel;
  uint32_t wybranyKolor;
  int aktualneNasycenie;
  int trybAnimacji;
  bool trybAuto;
};

// === FUNKCJA RESETOWANIA SYSTEMU ===
void resetujSystem() {
  Serial.println("=== RESET SYSTEMU ===");
  
  // Wyczyść wszystkie piksele
  pixels.clear();
  pixels.show();
  
  // Przywróć domyślne wartości
  jasnosc = 128;
  jasnoscPWMLED = 128;
  wybranyPiksel = 0;
  aktualnyIndeksKoloru = 1;
  aktualneNasycenie = 255;
  wybranyKolor = pixels.Color(150, 0, 0);
  trybAnimacji = 0;
  trybAuto = true;
  
  // Zastosuj ustawienia
  pixels.setBrightness(jasnosc);
  pixels.show();
  analogWrite(PWM_LED_PIN, jasnoscPWMLED);
  
  // Zapisz do EEPROM
  zapiszDoEEPROM();
  
  // Aktualizuj LCD
  lcdWymagaAktualizacji = true;
  
  // Pokaż komunikat na LCD
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SYSTEM RESET");
  lcd.setCursor(0, 1);
  lcd.print("Gotowy do pracy");
  delay(1500);
  
  Serial.println("System zresetowany do ustawien fabrycznych");
}

// === FUNKCJA ZWRACAJĄCA KOLOR Z NASYCENIEM ===
uint32_t pobierzKolorZNasyceniem(int colorIndex, int saturation) {
  if (colorIndex == 0) return pixels.Color(0, 0, 0); // Czarny zawsze czarny
  
  // Pobierz bazowy kolor
  uint32_t baseColor = colors[colorIndex];
  uint8_t r = (baseColor >> 16) & 0xFF;
  uint8_t g = (baseColor >> 8) & 0xFF;
  uint8_t b = baseColor & 0xFF;
  
  // Zastosuj nasycenie (0-255)
  r = (r * saturation) / 255;
  g = (g * saturation) / 255;
  b = (b * saturation) / 255;
  
  return pixels.Color(r, g, b);
}

// === FUNKCJA ZWRACAJĄCA NAZWĘ KOLORU ===
String pobierzNazweKoloru(int index) {
  if (index >= 0 && index < liczbaKolorow) return String(nazwyKolorow[index]);
  return "Nieznany";
}

// === WYCZYSZCZENIE PASKA PRZY WYŁĄCZENIU ANIMACJI ===
void wyczyscAnimacjeJesliPotrzeba() {
  if (trybAnimacji == 0) {
    pixels.clear();
    pixels.show();
    Serial.println("Animacja wylaczona - pasek LED wyczyszczony");
  }
}

// === DISPLAY MENU ===
void wyswietlMenu() {
  // Funkcja wyświetlania menu - implementacja zależna od potrzeb
}

// === SETUP ===
void setup() {
  Serial.begin(9600);
  pixels.begin();
  pixels.clear();
  pixels.setBrightness(jasnosc);
  pixels.show();
  
  lcd.init();
  lcd.backlight();
  
  pinMode(PWM_LED_PIN, OUTPUT);
  analogWrite(PWM_LED_PIN, jasnoscPWMLED);
  
  pinMode(ENCODER_PIN_A, INPUT_PULLUP);
  pinMode(ENCODER_PIN_B, INPUT_PULLUP);
  pinMode(ENCODER_BUTTON, INPUT_PULLUP);
  
  ostatniCLK = digitalRead(ENCODER_PIN_A);
  ostatniDT = digitalRead(ENCODER_PIN_B);
  ostatniStanPrzycisku = digitalRead(ENCODER_BUTTON);
  
  wczytajZEEPROM();
  
  lcd.setCursor(0, 0);
  lcd.print("LED CONTROLLER");
  lcd.setCursor(0, 1);
  lcd.print("Inicjalizacja...");
  delay(2000);  // Można zamienić na millis jeśli wymagane
  lcd.clear();
  
  Serial.println("System gotowy do pracy");
  wyswietlMenu();
  aktualizujLCD();
}

// === LOOP ===
void loop() {
  // Status wysyłany co 5 sekund 
  static unsigned long ostatnieWyslanie = 0;
  if (millis() - ostatnieWyslanie > 5000) {
    ostatnieWyslanie = millis();
    wyslij_status_do_COM();
  }
  
  if (!wPodmenu) {
    obslugujMenu();
  } else {
    obslugujPodmenu();
  }
  
  autoRegulujJasnosc();
  if (trybAnimacji > 0) uruchomAnimacje();
  aktualizujPWMLED();
  
  // LCD aktualizowany tylko gdy potrzeba
  if (lcdWymagaAktualizacji) {
    aktualizujLCD();
    lcdWymagaAktualizacji = false;
  }
}

// === MENU GŁÓWNE ===
void obslugujMenu() {
  int obecnyCLK = digitalRead(ENCODER_PIN_A);
  int obecnyDT = digitalRead(ENCODER_PIN_B);
  
  if (obecnyCLK != ostatniCLK && obecnyCLK == LOW) {
    if (obecnyDT == HIGH) indeksMenu++;
    else indeksMenu--;
    
    if (indeksMenu >= rozmiarMenu) indeksMenu = 0;
    if (indeksMenu < 0) indeksMenu = rozmiarMenu - 1;
    
    wyswietlMenu();
    lcdWymagaAktualizacji = true;
  }
  ostatniCLK = obecnyCLK;
  ostatniDT = obecnyDT;
  
  bool obecnyPrzycisk = digitalRead(ENCODER_BUTTON);
  if (obecnyPrzycisk == LOW && ostatniStanPrzycisku == HIGH) {
    if (millis() - ostatnieDebounce > opoznienieDebounce) {
      ostatnieDebounce = millis();
      if (indeksMenu == 5) { // Zapal wszystkie
        for (int i = 0; i < NUMPIXELS; i++) {
          pixels.setPixelColor(i, pixels.Color(100, 100, 100));
        }
        pixels.show();
      } else if (indeksMenu == 6) { // RESET/CLEAR
        resetujSystem();
      } else {
        wPodmenu = true;
        wejdzDoPodmenu();
        lcdWymagaAktualizacji = true;
      }
    }
  }
  ostatniStanPrzycisku = obecnyPrzycisk;
}

void wejdzDoPodmenu() {
  switch (indeksMenu) {
    case 0:
      Serial.println("Wejscie: Jasnosc LED");
      trybAuto = false;
      break;
    case 1:
      Serial.println("Wejscie: Wybor piksela");
      break;
    case 2:
      Serial.println("Wejscie: Kolor piksela");
      break;
    case 3:
      Serial.println("Wejscie: Nasycenie");
      break;
    case 4:
      Serial.println("Wejscie: Animacje");
      break;
  }
}

void obslugujPodmenu() {
  int obecnyCLK = digitalRead(ENCODER_PIN_A);
  int obecnyDT = digitalRead(ENCODER_PIN_B);
  
  if (obecnyCLK != ostatniCLK && obecnyCLK == LOW) {
    int kierunek = (obecnyDT == HIGH) ? 1 : -1;
    
    switch (indeksMenu) {
      case 0:  // Jasność LED
        jasnosc += kierunek * 10;
        jasnosc = constrain(jasnosc, 0, 255);
        pixels.setBrightness(jasnosc);
        pixels.show();
        lcdWymagaAktualizacji = true;
        break;
        
      case 1:  // Wybór piksela
        wybranyPiksel += kierunek;
        wybranyPiksel = constrain(wybranyPiksel, 0, NUMPIXELS - 1);
        lcdWymagaAktualizacji = true;
        break;
        
      case 2:  // Kolor piksela
        aktualnyIndeksKoloru += kierunek;
        if (aktualnyIndeksKoloru >= liczbaKolorow) aktualnyIndeksKoloru = 0;
        if (aktualnyIndeksKoloru < 0) aktualnyIndeksKoloru = liczbaKolorow - 1;
        
        // Teraz ustaw nowy kolor
        wybranyKolor = pobierzKolorZNasyceniem(aktualnyIndeksKoloru, aktualneNasycenie);
        
        pixels.setPixelColor(wybranyPiksel, wybranyKolor);
        pixels.show();
        lcdWymagaAktualizacji = true;
        break;
        
      case 3:  // Nasycenie
        aktualneNasycenie += kierunek * 10;
        aktualneNasycenie = constrain(aktualneNasycenie, 0, 255);
        wybranyKolor = pobierzKolorZNasyceniem(aktualnyIndeksKoloru, aktualneNasycenie);
        pixels.setPixelColor(wybranyPiksel, wybranyKolor);
        pixels.show();
        lcdWymagaAktualizacji = true;
        break;
        
      case 4:  // Animacje
        trybAnimacji += kierunek;
        if (trybAnimacji > 3) trybAnimacji = 0;
        if (trybAnimacji < 0) trybAnimacji = 3;
        if (trybAnimacji == 0) wyczyscAnimacjeJesliPotrzeba();
        lcdWymagaAktualizacji = true;
        break;
    }
  }
  ostatniCLK = obecnyCLK;
  ostatniDT = obecnyDT;
  
  bool obecnyPrzycisk = digitalRead(ENCODER_BUTTON);
  if (obecnyPrzycisk == LOW && ostatniStanPrzycisku == HIGH) {
    if (millis() - ostatnieDebounce > opoznienieDebounce) {
      ostatnieDebounce = millis();
      wPodmenu = false;
      zapiszDoEEPROM();
      wyswietlMenu();
      lcdWymagaAktualizacji = true;
    }
  }
  ostatniStanPrzycisku = obecnyPrzycisk;
}

void aktualizujLCD() {
  lcd.clear();

  if (!wPodmenu) {
    lcd.setCursor(0, 0);
    lcd.print("MENU:");
    lcd.setCursor(0, 1);
    lcd.print("> ");
    lcd.print(pozycjeMenu[indeksMenu]);
  } else {
    switch (indeksMenu) {
      case 0:
        lcd.setCursor(0, 0);
        lcd.print("Jasnosc paska:");
        lcd.setCursor(0, 1);
        lcd.print(jasnosc);
        lcd.print("/255");
        break;
      case 1:
        lcd.setCursor(0, 0);
        lcd.print("Piksel:");
        lcd.print(wybranyPiksel);
        lcd.setCursor(0, 1);
        lcd.print("Wybrany");
        break;
      case 2:
        lcd.setCursor(0, 0);
        lcd.print("Piksel ");
        lcd.print(wybranyPiksel);
        lcd.setCursor(0, 1);
        lcd.print(pobierzNazweKoloru(aktualnyIndeksKoloru));
        break;
      case 3:
        lcd.setCursor(0, 0);
        lcd.print("Nasycenie:");
        lcd.setCursor(0, 1);
        lcd.print(aktualneNasycenie);
        lcd.print("/255 (");
        lcd.print((aktualneNasycenie * 100) / 255);
        lcd.print("%)");
        break;
      case 4:
        lcd.setCursor(0, 0);
        lcd.print("Animacja:");
        lcd.setCursor(0, 1);
        switch (trybAnimacji) {
          case 0: lcd.print("Brak"); break;
          case 1: lcd.print("Tecza"); break;
          case 2: lcd.print("Disco"); break;
          case 3: lcd.print("Neon"); break;
        }
        break;
    }
  }
}

void autoRegulujJasnosc() {
  if (!trybAuto || trybAnimacji > 0) return;
  if (millis() - ostatnieSprawdzenieOdleglosci > 1000) {
    ostatnieSprawdzenieOdleglosci = millis();
    float d = hcsr04.distanceInMillimeters() / 10.0;
    if (d >= 2 && d <= 400) {
      odleglosc = d;
      int cel = map(constrain(odleglosc, 5, 100), 5, 100, 50, 255);
      if (abs(jasnosc - cel) > 10) {
        jasnosc = cel;
        pixels.setBrightness(jasnosc);
        pixels.show();
        Serial.print("Auto jasnosc: ");
        Serial.print(jasnosc);
        Serial.print(" (odleglosc: ");
        Serial.print(odleglosc);
        Serial.println(" cm)");
        lcdWymagaAktualizacji = true;
      }
    }
  }
}

void aktualizujPWMLED() {
  if (millis() - ostatnieOdswiezeniePWM > 200) {
    ostatnieOdswiezeniePWM = millis();
    int zapalonych = 0;
    for (int i = 0; i < NUMPIXELS; i++) {
      if (pixels.getPixelColor(i) != 0) zapalonych++;
    }
    int bazowePWM = map(zapalonych, 0, NUMPIXELS, 50, 255);
    int mnoznik = (trybAnimacji > 0) ? 150 : 100;
    jasnoscPWMLED = constrain((bazowePWM * mnoznik) / 100, 0, 255);
    analogWrite(PWM_LED_PIN, jasnoscPWMLED);
  }
}

void uruchomAnimacje() {
  static int krok = 0;
  if (millis() - ostatniCzasAnimacji > 300) {
    ostatniCzasAnimacji = millis();
    switch (trybAnimacji) {
      case 1: // Tęcza - kolorowy gradient
        for (int i = 0; i < NUMPIXELS; i++) {
          int odcien = (krok * 10 + i * 30) % 360;
          pixels.setPixelColor(i, konwertujHSVnaRGB(odcien, 255, 150));
        }
        break;
      case 2: // Disco - magenta i zielony na przemian
        for (int i = 0; i < NUMPIXELS; i++) {
          if ((i + krok) % 2 == 0)
            pixels.setPixelColor(i, pixels.Color(150, 0, 150)); // Magenta
          else
            pixels.setPixelColor(i, pixels.Color(0, 150, 0));   // Zielony
        }
        break;
      case 3: // Neon - cyan i pomarańczowy
        for (int i = 0; i < NUMPIXELS; i++) {
          if ((i + krok) % 3 == 0)
            pixels.setPixelColor(i, pixels.Color(0, 150, 150)); // Cyan
          else if ((i + krok) % 3 == 1)
            pixels.setPixelColor(i, pixels.Color(150, 75, 0));  // Pomarańczowy
          else
            pixels.setPixelColor(i, pixels.Color(0, 0, 0));     // Czarny (przerwa)
        }
        break;
    }
    pixels.show();
    krok = (krok + 1) % NUMPIXELS;
  }
}

uint32_t konwertujHSVnaRGB(int h, int s, int v) {
  int r, g, b, i = h / 60, f = h % 60;
  int p = (v * (255 - s)) / 255;
  int q = (v * (255 - (s * f) / 60)) / 255;
  int t = (v * (255 - (s * (60 - f)) / 60)) / 255;
  switch (i) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    case 5: r = v; g = p; b = q; break;
    default: r = g = b = 0;
  }
  return pixels.Color(r, g, b);
}

void zapiszDoEEPROM() {
  StanSystemu s = {jasnosc, jasnoscPWMLED, wybranyPiksel, wybranyKolor, aktualneNasycenie, trybAnimacji, trybAuto};
  EEPROM.put(adresEEPROM, s);
  Serial.println("Stan zapisany do EEPROM");
}

void wczytajZEEPROM() {
  StanSystemu s;
  EEPROM.get(adresEEPROM, s);
  if (s.jasnosc >= 0 && s.jasnosc <= 255) {
    jasnosc = s.jasnosc;
    jasnoscPWMLED = s.jasnoscPWMLED;
    wybranyPiksel = s.wybranyPiksel;
    wybranyKolor = s.wybranyKolor;
    aktualneNasycenie = constrain(s.aktualneNasycenie, 0, 255);
    trybAnimacji = s.trybAnimacji;
    trybAuto = s.trybAuto;
    pixels.setBrightness(jasnosc);
    analogWrite(PWM_LED_PIN, jasnoscPWMLED);
  }
}

void wyslij_status_do_COM() {
  // Skrócona wersja statusu - mniej danych = szybsze wysyłanie
  Serial.print("J:");
  Serial.print(jasnosc);
  Serial.print(" P:");
  Serial.print(wybranyPiksel);
  Serial.print(" N:");
  Serial.print(aktualneNasycenie);
  Serial.print(" A:");
  Serial.print(trybAnimacji);
  Serial.print(" O:");
  Serial.print(odleglosc);
  Serial.println("cm");
}
