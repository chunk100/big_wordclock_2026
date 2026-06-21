#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_NeoPixel.h>
#include <avr/pgmspace.h>

// All structs must be declared before any function that uses them.
// The Arduino IDE auto-prototype pass sees function signatures before the
// full file is parsed, so structs used in parameters must come first.
struct ColourRGB { uint8_t r, g, b; };

struct Word {
  uint8_t startPixel;
  uint8_t endPixel;
  uint8_t stripType;   // 0 = RGBW, 1 = WS
};

struct BtnState {
  bool     last;
  bool     raw;
  uint32_t rawChangeAt;
  uint32_t pressedAt;
  bool     longFired;
};

// =======================================================
// WORD CLOCK - menu + mode system
//
// Buttons (INPUT_PULLUP, pressed = LOW):
//   D2 = UP    scroll menu up / increment value
//   D4 = MID   long press = menu; short press = select/accept
//   D3 = DOWN  scroll menu down / decrement value
//
// Modes (menu words one..six):
//   1 = Demo (7 animations ~3s each)
//   2 = Countdown ten..one
//   3 = Colour picker
//   4 = Rainbow clock
//   5 = Night mode  (off 22:00-07:00, clock otherwise)
//   6 = Set clock   (adjust minutes, writes RTC)
//
// Colour explosion fires automatically whenever the hour changes
// in MODE_CLOCK, MODE_2_RAINBOW, and MODE_5_NIGHT.
// =======================================================

// ---- NeoPixel ----
#define PIN_RGBW  5
#define NUM_RGBW  115
#define PIN_WS    6
#define NUM_WS    63
#define NUM_PIXELS (NUM_RGBW + NUM_WS)

Adafruit_NeoPixel stripRGBW(NUM_RGBW, PIN_RGBW, NEO_GRBW + NEO_KHZ800);
Adafruit_NeoPixel stripWS  (NUM_WS,   PIN_WS,   NEO_GRB  + NEO_KHZ800);

// ---- RTC ----
RTC_DS1307 rtc;

// -------------------------------------------------------
// Word table - all in PROGMEM
// -------------------------------------------------------
const char wEvening[]    PROGMEM = "Evening";
const char wThursday[]   PROGMEM = "Thursday";
const char wMid[]        PROGMEM = "Mid";
const char wNight[]      PROGMEM = "night";
const char wDay[]        PROGMEM = "day";
const char wOclock[]     PROGMEM = "oclock";
const char wEleven[]     PROGMEM = "eleven";
const char wTwelve[]     PROGMEM = "twelve";
const char wTen[]        PROGMEM = "ten";
const char wNine[]       PROGMEM = "nine";
const char wEight[]      PROGMEM = "eight";
const char wFriday[]     PROGMEM = "Friday";
const char wFour[]       PROGMEM = "four";
const char wFive[]       PROGMEM = "five";
const char wSix[]        PROGMEM = "six";
const char wSeven[]      PROGMEM = "seven";
const char wWednesday[]  PROGMEM = "Wednesday";
const char wThree[]      PROGMEM = "three";
const char wTwo[]        PROGMEM = "two";
const char wOne[]        PROGMEM = "one";
const char wPast[]       PROGMEM = "past";
const char wQuarter[]    PROGMEM = "quarter";
const char wHalf[]       PROGMEM = "half";
const char wFiveto[]     PROGMEM = "fiveto";
const char wTo[]         PROGMEM = "to";
const char wTwenty[]     PROGMEM = "twenty";
const char wTenMin[]     PROGMEM = "ten(min)";
const char wJustAfter[]  PROGMEM = "just after";
const char wSaturday[]   PROGMEM = "Saturday";
const char wAlmost[]     PROGMEM = "almost";
const char wAbout[]      PROGMEM = "about";
const char wMorning[]    PROGMEM = "morning";
const char wSunday[]     PROGMEM = "Sunday";
const char wItIs[]       PROGMEM = "It is";
const char wMonday[]     PROGMEM = "Monday";
const char wAfternoon[]  PROGMEM = "afternoon";
const char wTuesday[]    PROGMEM = "Tuesday";

const char* const wordNames[] PROGMEM = {
  wEvening, wThursday, wMid, wNight, wDay, wOclock,       // 0-5
  wEleven, wTwelve, wTen, wNine, wEight, wFriday,         // 6-11
  wFour, wFive, wSix, wSeven, wWednesday, wThree, wTwo, wOne, // 12-19
  wPast, wQuarter, wHalf, wFiveto, wTo,                   // 20-24
  wTwenty, wTenMin, wJustAfter, wSaturday, wAlmost, wAbout, // 25-30
  wMorning, wSunday, wItIs, wMonday, wAfternoon, wTuesday,  // 31-36
};
const Word wordDefs[] PROGMEM = {
  {  1,  4, 0},{  8, 14, 0},{ 18, 19, 0},{ 20, 21, 0},{ 22, 23, 0},{ 24, 28, 0}, // 0-5
  { 29, 34, 0},{ 35, 39, 0},{ 40, 43, 0},{ 44, 49, 0},{ 50, 53, 0},{ 54, 58, 0}, // 6-11
  { 59, 62, 0},{ 63, 66, 0},{ 67, 70, 0},{ 71, 75, 0},{ 76, 81, 0},{ 82, 86, 0},{ 87, 90, 0},{ 91, 94, 0}, // 12-19
  { 95, 98, 0},{ 99,104, 0},{105,108, 0},{109,113, 0},{114,115, 0}, // 20-24
  {  1,  5, 1},{  6,  8, 1},{  9, 15, 1},{ 16, 22, 1},{ 23, 28, 1},{ 29, 34, 1}, // 25-30
  { 35, 38, 1},{ 39, 44, 1},{ 45, 47, 1},{ 48, 53, 1},{ 54, 57, 1},{ 58, 63, 1}, // 31-36
};
const uint8_t NUM_WORDS = sizeof(wordDefs) / sizeof(wordDefs[0]);

// -------------------------------------------------------
// Pixel coordinate arrays in PROGMEM (for animations)
// -------------------------------------------------------
const int16_t RGBW_X_P[115] PROGMEM = {
     0, 166, 332, 498, 664, 830, 996,1162,1328,1494,1660,1826,1992,2158,2324,2490,
  2656,2822,2988,3154,3320,3486,3430,2084,1918,1752,1586,1420,
   820, 986,1152,1318,1484,1650,1816,1982,2148,2314,2480,
  2950,2784,2618,2452,2286,2120,1954,1788,1622,1456,1290,1124, 958, 792,
   550, 470, 370, 280, 180,
   480, 646, 812, 978,1144,1310,1476,1642,1808,1974,2140,2306,2472,2638,2804,2970,3136,
  2850,2970,3060,3150,3250,3350,
  3100,2934,2768,2602,2436,2270,2104,1938,1772,1606,1440,1274,1108, 942, 776, 610, 444,
   460, 626, 792, 958,1124,1290,1456,1622,1788,1954,2120,2286,2452,2618,2784,2950,3116
};
const int16_t RGBW_Y_P[115] PROGMEM = {
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,300,300,400,400,400,400,400,
   670,670,670,670,670,670,670,670,670,670,670,
   980,980,980,980,980,980,980,980,980,980,980,980,980,980,
   430,550,700,800,950,
  1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,1350,
   450, 550, 720, 850,1000,1150,
  1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,1700,
  2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000,2000
};
const int16_t WS_X_P[63] PROGMEM = {
  2880,2714,2548,2382,2216,2050,1884,1718,1552,1386,1220,1054, 888, 722, 556,
   390, 300, 250, 180, 120,  50,   0,
   880,1046,1212,1378,1544,1710,1876,2042,2208,2374,2540,2706,
   480, 314, 148,   0,
   680, 790, 960,1100,1260,1400,1600,1766,1932,
  2040,2190,2350,2500,2640,2800,2930,3096,3262,3428,
  3330,3380,3420,3480,3510,3550
};
const int16_t WS_Y_P[63] PROGMEM = {
  2350,2350,2350,2350,2350,2350,2350,2350,2350,2350,2350,2350,2350,2350,2350,
  2650,2490,2350,2200,2030,1890,1750,
  2650,2650,2650,2650,2650,2650,2650,2650,2650,2650,2650,2650,
  3300,3300,3300,3300,
  2980,3050,3130,3200,3270,3350,3000,3000,3000,
  3350,3300,3250,3200,3150,3090,3350,3350,3350,3350,
  2550,2380,2230,2050,1900,1750
};

inline float px(const int16_t* arr, uint8_t i) {
  return (float)pgm_read_word(&arr[i]) / 10.0f;
}

// -------------------------------------------------------
// Colour palette in PROGMEM
// -------------------------------------------------------
const ColourRGB palette[] PROGMEM = {
  {255,255,255},{255,180, 80},{255,  0,  0},{255, 80,  0},{255,140,  0},
  {255,220,  0},{128,255,  0},{  0,255,  0},{  0,255, 80},{  0,255,255},
  {  0,160,255},{  0,  0,255},{ 60,  0,255},{148,  0,255},{200,  0,255},
  {255,  0,255},{255,  0,128},{255, 20,100},{100,200,255},{100,255,180},
};
const uint8_t NUM_COLOURS = sizeof(palette) / sizeof(palette[0]);

const char cn00[] PROGMEM="White";       const char cn01[] PROGMEM="Warm white";
const char cn02[] PROGMEM="Red";         const char cn03[] PROGMEM="Orange";
const char cn04[] PROGMEM="Amber";       const char cn05[] PROGMEM="Yellow";
const char cn06[] PROGMEM="Lime";        const char cn07[] PROGMEM="Green";
const char cn08[] PROGMEM="Spring grn";  const char cn09[] PROGMEM="Cyan";
const char cn10[] PROGMEM="Sky blue";    const char cn11[] PROGMEM="Blue";
const char cn12[] PROGMEM="Indigo";      const char cn13[] PROGMEM="Violet";
const char cn14[] PROGMEM="Purple";      const char cn15[] PROGMEM="Magenta";
const char cn16[] PROGMEM="Rose";        const char cn17[] PROGMEM="Hot pink";
const char cn18[] PROGMEM="Ice blue";    const char cn19[] PROGMEM="Mint";
const char* const paletteNames[] PROGMEM = {
  cn00,cn01,cn02,cn03,cn04,cn05,cn06,cn07,cn08,cn09,
  cn10,cn11,cn12,cn13,cn14,cn15,cn16,cn17,cn18,cn19,
};

ColourRGB getPalette(uint8_t idx) {
  ColourRGB c; memcpy_P(&c,&palette[idx],sizeof(ColourRGB)); return c;
}
void printColourName(uint8_t idx) {
  Serial.print((__FlashStringHelper*)pgm_read_word(&paletteNames[idx]));
}

uint8_t activeColour = 2;   // default red

// -------------------------------------------------------
// Button pins & timing
// -------------------------------------------------------
#define BTN_UP        2
#define BTN_MID       4
#define BTN_DN        3
#define DEBOUNCE_MS   20
#define LONGPRESS_MS  1000
#define TIMEOUT_MS    10000UL

BtnState btnUp, btnMid, btnDn;

// -------------------------------------------------------
// State machine
// -------------------------------------------------------
enum Mode {
  MODE_CLOCK,
  MODE_MENU,
  MODE_1_COLOUR,
  MODE_2_RAINBOW,
  MODE_3_COUNTDOWN,
  MODE_4_DEMO,
  MODE_5_NIGHT,
  MODE_6_SET_CLOCK,
};

const Mode menuModes[] PROGMEM = {
  MODE_4_DEMO,   MODE_3_COUNTDOWN, MODE_1_COLOUR,
  MODE_2_RAINBOW, MODE_5_NIGHT,   MODE_6_SET_CLOCK,
};
const uint8_t NUM_MENU_MODES = sizeof(menuModes)/sizeof(menuModes[0]);

const char ms0[] PROGMEM="one";   const char ms1[] PROGMEM="two";
const char ms2[] PROGMEM="three"; const char ms3[] PROGMEM="four";
const char ms4[] PROGMEM="five";  const char ms5[] PROGMEM="six";
const char* const menuWords[] PROGMEM = {ms0,ms1,ms2,ms3,ms4,ms5};

Mode    mode       = MODE_CLOCK;
uint8_t lastMinute = 255;
uint8_t lastHour   = 255;   // for explosion on hour change

uint32_t modeEnteredAt;
bool     flashOn  = true;
uint32_t lastFlash;
uint8_t  menuSel  = 0;

// Mode 1: colour picker
uint8_t colourSel    = 2;
uint8_t colourBefore = 2;

// Mode 2: rainbow clock
bool     rainbowMode     = false;
uint8_t  rainbowOffset   = 0;
uint32_t rainbowLastTick = 0;
uint8_t  rainbowWordHue  = 0;

// Mode 3: countdown
// ten=8,nine=9,eight=10,seven=15,six=14,five=13,four=12,three=17,two=18,one=19
const uint8_t countdownIdx[] PROGMEM = {8,9,10,15,14,13,12,17,18,19};
const uint8_t COUNTDOWN_STEPS = 10;
uint8_t  countdownStep;
uint32_t countdownLastStep;

// Mode 4: demo
uint8_t  demoStep;
#define DEMO_STEP_MS 3000UL
#define NUM_DEMO_STEPS 7

// Mode 6: set clock
uint8_t setHour, setMin, setDow;

// -------------------------------------------------------
// Shared animation scratch buffer (union - only one
// animation runs at a time so they safely share RAM)
// -------------------------------------------------------
#define METEOR_COUNT 5
union AnimScratch {
  struct { float y[METEOR_COUNT]; uint8_t hue[METEOR_COUNT]; } meteor;
  struct { uint8_t bri[NUM_PIXELS]; int8_t dir[NUM_PIXELS]; uint8_t hue[NUM_PIXELS]; } twinkle;
};
static AnimScratch anim;

// -------------------------------------------------------
// Low-level pixel helpers
// -------------------------------------------------------
void clearAll() { stripRGBW.clear(); stripWS.clear(); }

void setRGBWpix(uint8_t i, uint8_t r, uint8_t g, uint8_t b) {
  stripRGBW.setPixelColor(i, stripRGBW.Color(r,g,b,0));
}
void setRGBWpacked(uint8_t i, uint32_t c) {
  setRGBWpix(i,(c>>16)&0xFF,(c>>8)&0xFF,c&0xFF);
}
uint32_t hsvColor(uint8_t hue, uint8_t sat, uint8_t val) {
  return stripWS.ColorHSV((uint16_t)hue*257, sat, val);
}

// -------------------------------------------------------
// Word display helpers
// -------------------------------------------------------
int findWord(const char* name) {
  for (uint8_t i=0;i<NUM_WORDS;i++) {
    if (strcmp_P(name,(const char*)pgm_read_word(&wordNames[i]))==0) return i;
  }
  return -1;
}

void lightWordIdx(uint8_t idx) {
  Word w; memcpy_P(&w,&wordDefs[idx],sizeof(Word));
  uint8_t r,g,b;
  if (rainbowMode) {
    uint32_t c=hsvColor((uint8_t)(rainbowOffset+rainbowWordHue),255,200);
    r=(c>>16)&0xFF; g=(c>>8)&0xFF; b=c&0xFF;
    rainbowWordHue+=37;
  } else {
    ColourRGB c=getPalette(activeColour); r=c.r; g=c.g; b=c.b;
  }
  uint8_t s=w.startPixel-1, e=w.endPixel-1;
  if (w.stripType==0) for(uint8_t i=s;i<=e;i++) stripRGBW.setPixelColor(i,stripRGBW.Color(r,g,b,0));
  else                for(uint8_t i=s;i<=e;i++) stripWS.setPixelColor(i,stripWS.Color(r,g,b));
}

void lightWordIdxRGB(uint8_t idx, uint8_t r, uint8_t g, uint8_t b) {
  Word w; memcpy_P(&w,&wordDefs[idx],sizeof(Word));
  uint8_t s=w.startPixel-1, e=w.endPixel-1;
  if (w.stripType==0) for(uint8_t i=s;i<=e;i++) stripRGBW.setPixelColor(i,stripRGBW.Color(r,g,b,0));
  else                for(uint8_t i=s;i<=e;i++) stripWS.setPixelColor(i,stripWS.Color(r,g,b));
}

void addWord(const char* name) {
  int idx=findWord(name);
  if (idx<0) { if(!rainbowMode){ Serial.print(F("[?")); Serial.print(name); Serial.print(F("] ")); } return; }
  lightWordIdx(idx);
  if (!rainbowMode) {
    Serial.print((__FlashStringHelper*)pgm_read_word(&wordNames[idx]));
    Serial.print(' ');
  }
}

bool addHour(uint8_t hour24, bool useMid) {
  uint8_t h12=hour24%12;
  if (h12==0) {
    if (useMid) { addWord("Mid"); addWord(hour24%24==0?"night":"day"); return true; }
    addWord("twelve"); return false;
  }
  // one=19,two=18,three=17,four=12,five=13,six=14,seven=15,eight=10,nine=9,ten=8,eleven=6
  static const uint8_t hourIdx[12] PROGMEM = {0,19,18,17,12,13,14,15,10,9,8,6};
  uint8_t idx=pgm_read_byte(&hourIdx[h12]);
  lightWordIdx(idx);
  if (!rainbowMode) { Serial.print((__FlashStringHelper*)pgm_read_word(&wordNames[idx])); Serial.print(' '); }
  return false;
}

void showTime(uint8_t h, uint8_t m, uint8_t dow) {
  clearAll();
  rainbowWordHue=0;
  if (!rainbowMode) {
    if(h<10) Serial.print('0'); Serial.print(h); Serial.print(':');
    if(m<10) Serial.print('0'); Serial.print(m); Serial.print(F("  ->  "));
  }
  addWord("It is");
  uint8_t base=m/5*5, o=m%5, am=(o<=2)?base:(uint8_t)(base+5);
  if      (o==1)        addWord("just after");
  else if (o==2||o==3) addWord("about");
  else if (o==4)       addWord("almost");
  uint8_t namedHour=(am<=30)?h:(uint8_t)(h+1);
  bool wantOclock=false;
  switch(am){
    case 0:  wantOclock=true; break;
    case 5:  addWord("fiveto");   addWord("past"); break;
    case 10: addWord("ten(min)"); addWord("past"); break;
    case 15: addWord("quarter");  addWord("past"); break;
    case 20: addWord("twenty");   addWord("past"); break;
    case 25: addWord("twenty");   addWord("fiveto"); addWord("past"); break;
    case 30: addWord("half");     addWord("past"); break;
    case 35: addWord("twenty");   addWord("fiveto"); addWord("to"); break;
    case 40: addWord("twenty");   addWord("to"); break;
    case 45: addWord("quarter");  addWord("to"); break;
    case 50: addWord("ten(min)"); addWord("to"); break;
    case 55: addWord("fiveto");   addWord("to"); break;
    case 60: wantOclock=true; break;
  }
  bool useMid=(h==0&&m<=29)||(h==23&&m>=31)||(h==12&&m<=29)||(h==11&&m>=31);
  bool litMid=addHour(namedHour,useMid);
  if (wantOclock&&!litMid) addWord("oclock");
  if (!(litMid&&m==0)) {
    if(h<12) addWord("morning"); else if(h<18) addWord("afternoon"); else addWord("Evening");
  }
  // Sun=32,Mon=34,Tue=36,Wed=16,Thu=1,Fri=11,Sat=28
  static const uint8_t dowIdx[7] PROGMEM = {32,34,36,16,1,11,28};
  if (dow<7) {
    uint8_t idx=pgm_read_byte(&dowIdx[dow]);
    lightWordIdx(idx);
    if (!rainbowMode) { Serial.print((__FlashStringHelper*)pgm_read_word(&wordNames[idx])); Serial.print(' '); }
  }
  if (!rainbowMode) Serial.println();
  stripRGBW.show(); stripWS.show();
}

void showMenuWord(uint8_t slot) {
  clearAll();
  const char* p=(const char*)pgm_read_word(&menuWords[slot]);
  if (!rainbowMode) { Serial.print(F("[MENU] ")); Serial.println((__FlashStringHelper*)p); }
  char buf[8]; strncpy_P(buf,p,sizeof(buf)-1); buf[sizeof(buf)-1]='\0';
  addWord(buf);
  stripRGBW.show(); stripWS.show();
}

// -------------------------------------------------------
// Colour explosion - fires on hour change in all clock modes
// -------------------------------------------------------
void anim_colourExplosion(uint32_t durationMs) {
  const float cx=178.0f, cy=175.0f;
  uint8_t hueOffset=0;
  uint32_t start=millis();
  while (millis()-start < durationMs) {
    for (float radius=-20.0f; radius<=380.0f; radius+=3.0f) {
      for (uint8_t i=0;i<NUM_RGBW;i++) {
        float dx=px(RGBW_X_P,i)-cx, dy=px(RGBW_Y_P,i)-cy, d=sqrt(dx*dx+dy*dy), dist=radius-d;
        uint8_t br=0;
        if(dist>=0&&dist<30.0f)     br=(uint8_t)(255.0f*(1.0f-dist/30.0f));
        else if(dist<0&&dist>-15.0f) br=(uint8_t)(255.0f*(1.0f+dist/15.0f));
        setRGBWpacked(i,hsvColor(hueOffset+(uint8_t)(d*0.5f),255,br));
      }
      for (uint8_t i=0;i<NUM_WS;i++) {
        float dx=px(WS_X_P,i)-cx, dy=px(WS_Y_P,i)-cy, d=sqrt(dx*dx+dy*dy), dist=radius-d;
        uint8_t br=0;
        if(dist>=0&&dist<30.0f)     br=(uint8_t)(255.0f*(1.0f-dist/30.0f));
        else if(dist<0&&dist>-15.0f) br=(uint8_t)(255.0f*(1.0f+dist/15.0f));
        stripWS.setPixelColor(i,hsvColor(hueOffset+(uint8_t)(d*0.5f),255,br));
      }
      stripRGBW.show(); stripWS.show(); delay(4);
      if (millis()-start>=durationMs) goto explosion_done;
    }
    hueOffset+=40;
  }
  explosion_done:;
}

// -------------------------------------------------------
// Demo animations
// -------------------------------------------------------
void anim_rainbowSwipeUp() {
  for (float front=-30.0f; front<=380.0f; front+=3.0f) {
    for (uint8_t i=0;i<NUM_RGBW;i++) {
      float dist=front-px(RGBW_Y_P,i);
      if(dist>=0&&dist<60.0f)    { uint8_t h=(uint8_t)(dist/60.0f*255.0f),br=(dist<15.0f)?(uint8_t)(dist/15.0f*255.0f):255; setRGBWpacked(i,hsvColor(h,255,br)); }
      else if(dist>=60.0f)       { setRGBWpacked(i,hsvColor(255,255,255)); }
      else                       { setRGBWpix(i,0,0,0); }
    }
    for (uint8_t i=0;i<NUM_WS;i++) {
      float dist=front-px(WS_Y_P,i);
      if(dist>=0&&dist<60.0f)    { uint8_t h=(uint8_t)(dist/60.0f*255.0f),br=(dist<15.0f)?(uint8_t)(dist/15.0f*255.0f):255; stripWS.setPixelColor(i,hsvColor(h,255,br)); }
      else if(dist>=60.0f)       { stripWS.setPixelColor(i,hsvColor(255,255,255)); }
      else                       { stripWS.setPixelColor(i,0); }
    }
    stripRGBW.show(); stripWS.show(); delay(6);
  }
}

void anim_swipeRightGreen() {
  for (float front=-20.0f; front<=375.0f; front+=3.0f) {
    for (uint8_t i=0;i<NUM_RGBW;i++) { float d=front-px(RGBW_X_P,i); uint8_t br=(d>=0)?255:(d>-15.0f)?(uint8_t)(255.0f*(1.0f+d/15.0f)):0; setRGBWpix(i,0,br,0); }
    for (uint8_t i=0;i<NUM_WS;i++)   { float d=front-px(WS_X_P,i);   uint8_t br=(d>=0)?255:(d>-15.0f)?(uint8_t)(255.0f*(1.0f+d/15.0f)):0; stripWS.setPixelColor(i,stripWS.Color(0,br,0)); }
    stripRGBW.show(); stripWS.show(); delay(6);
  }
}

void anim_rainbowSpiral(uint32_t durationMs) {
  const float cx=178.0f, cy=175.0f;
  uint8_t offset=0; uint32_t start=millis();
  while (millis()-start<durationMs) {
    for (uint8_t i=0;i<NUM_RGBW;i++) { float dx=px(RGBW_X_P,i)-cx,dy=px(RGBW_Y_P,i)-cy; setRGBWpacked(i,hsvColor(offset+(uint8_t)((atan2(dy,dx)+3.14159f)/(2.0f*3.14159f)*255.0f),255,220)); }
    for (uint8_t i=0;i<NUM_WS;i++)   { float dx=px(WS_X_P,i)-cx,  dy=px(WS_Y_P,i)-cy;   stripWS.setPixelColor(i,hsvColor(offset+(uint8_t)((atan2(dy,dx)+3.14159f)/(2.0f*3.14159f)*255.0f),255,220)); }
    stripRGBW.show(); stripWS.show(); offset+=6; delay(8);
  }
}

void anim_meteorShower(uint32_t durationMs) {
  for (uint8_t m=0;m<METEOR_COUNT;m++) { anim.meteor.y[m]=335.0f+(m*70.0f); anim.meteor.hue[m]=m*51; }
  uint32_t start=millis();
  while (millis()-start<durationMs) {
    for (uint8_t m=0;m<METEOR_COUNT;m++) {
      anim.meteor.y[m]-=4.0f;
      if(anim.meteor.y[m]<-40.0f){ anim.meteor.y[m]=335.0f+random(0,100); anim.meteor.hue[m]=random(0,255); }
    }
    for (uint8_t i=0;i<NUM_RGBW;i++) {
      float y=px(RGBW_Y_P,i); uint8_t r=0,g=0,b=0;
      for (uint8_t m=0;m<METEOR_COUNT;m++) { float dist=anim.meteor.y[m]-y; if(dist>=0&&dist<35.0f){ uint8_t br=(uint8_t)(255.0f*(1.0f-dist/35.0f)); uint32_t c=hsvColor(anim.meteor.hue[m],220,br); r=min(255,r+(int)((c>>16)&0xFF)); g=min(255,g+(int)((c>>8)&0xFF)); b=min(255,b+(int)(c&0xFF)); } }
      setRGBWpix(i,r,g,b);
    }
    for (uint8_t i=0;i<NUM_WS;i++) {
      float y=px(WS_Y_P,i); uint8_t r=0,g=0,b=0;
      for (uint8_t m=0;m<METEOR_COUNT;m++) { float dist=anim.meteor.y[m]-y; if(dist>=0&&dist<35.0f){ uint8_t br=(uint8_t)(255.0f*(1.0f-dist/35.0f)); uint32_t c=hsvColor(anim.meteor.hue[m],220,br); r=min(255,r+(int)((c>>16)&0xFF)); g=min(255,g+(int)((c>>8)&0xFF)); b=min(255,b+(int)(c&0xFF)); } }
      stripWS.setPixelColor(i,stripWS.Color(r,g,b));
    }
    stripRGBW.show(); stripWS.show(); delay(10);
  }
}

void anim_twinkleStars(uint32_t durationMs) {
  for (uint16_t i=0;i<NUM_PIXELS;i++) { anim.twinkle.bri[i]=0; anim.twinkle.dir[i]=0; anim.twinkle.hue[i]=random(0,255); }
  uint32_t start=millis();
  while (millis()-start<durationMs) {
    if(random(0,2)==0){ uint16_t idx=random(0,NUM_PIXELS); if(anim.twinkle.dir[idx]==0){ anim.twinkle.dir[idx]=15+random(0,15); anim.twinkle.hue[idx]=random(0,255); } }
    for (uint16_t i=0;i<NUM_PIXELS;i++) {
      if(anim.twinkle.dir[i]>0){ anim.twinkle.bri[i]=min(255,(int)anim.twinkle.bri[i]+anim.twinkle.dir[i]); if(anim.twinkle.bri[i]>=255) anim.twinkle.dir[i]=-anim.twinkle.dir[i]; }
      else if(anim.twinkle.dir[i]<0){ anim.twinkle.bri[i]=(anim.twinkle.bri[i]>(uint8_t)(-anim.twinkle.dir[i]))?anim.twinkle.bri[i]+anim.twinkle.dir[i]:0; if(anim.twinkle.bri[i]==0) anim.twinkle.dir[i]=0; }
    }
    for (uint8_t i=0;i<NUM_RGBW;i++) setRGBWpacked(i,hsvColor(anim.twinkle.hue[i],200,anim.twinkle.bri[i]));
    for (uint8_t i=0;i<NUM_WS;i++)   stripWS.setPixelColor(i,hsvColor(anim.twinkle.hue[NUM_RGBW+i],200,anim.twinkle.bri[NUM_RGBW+i]));
    stripRGBW.show(); stripWS.show(); delay(8);
  }
}

void anim_colourChase(uint32_t durationMs) {
  const float cx=178.0f, cy=175.0f;
  uint8_t hue=0; float angle=0;
  uint32_t start=millis();
  while (millis()-start<durationMs) {
    for (uint8_t i=0;i<NUM_RGBW;i++) {
      float dx=px(RGBW_X_P,i)-cx, dy=px(RGBW_Y_P,i)-cy;
      float a=atan2(dy,dx)+3.14159f, diff=fabs(a-angle);
      if(diff>3.14159f) diff=2.0f*3.14159f-diff;
      uint8_t br=(diff<0.4f)?(uint8_t)(255.0f*(1.0f-diff/0.4f)):0;
      setRGBWpacked(i,hsvColor(hue,255,br));
    }
    for (uint8_t i=0;i<NUM_WS;i++) {
      float dx=px(WS_X_P,i)-cx, dy=px(WS_Y_P,i)-cy;
      float a=atan2(dy,dx)+3.14159f, diff=fabs(a-angle);
      if(diff>3.14159f) diff=2.0f*3.14159f-diff;
      uint8_t br=(diff<0.4f)?(uint8_t)(255.0f*(1.0f-diff/0.4f)):0;
      stripWS.setPixelColor(i,hsvColor(hue,255,br));
    }
    stripRGBW.show(); stripWS.show();
    angle+=0.12f;
    if(angle>2.0f*3.14159f){ angle=0; hue+=20; }
    delay(8);
  }
}

// -------------------------------------------------------
// Button polling
// -------------------------------------------------------
void initBtn(BtnState& b, uint8_t pin) {
  pinMode(pin,INPUT_PULLUP);
  b.last=HIGH; b.raw=HIGH; b.rawChangeAt=0; b.pressedAt=0; b.longFired=false;
}
uint8_t pollBtn(BtnState& b, uint8_t pin) {
  bool reading=digitalRead(pin); uint32_t now=millis();
  if(reading!=b.raw){ b.raw=reading; b.rawChangeAt=now; }
  if(now-b.rawChangeAt<DEBOUNCE_MS) return 0;
  if(reading!=b.last){ b.last=reading; if(reading==LOW){ b.pressedAt=now; b.longFired=false; } else if(!b.longFired) return 1; }
  if(b.last==LOW&&!b.longFired&&now-b.pressedAt>=LONGPRESS_MS){ b.longFired=true; return 2; }
  return 0;
}

// -------------------------------------------------------
// Flash ticker
// -------------------------------------------------------
void tickFlash(uint32_t now, void(*fn)()) {
  if(now-lastFlash>=500){ lastFlash=now; flashOn=!flashOn; if(flashOn) fn(); else{clearAll();stripRGBW.show();stripWS.show();} }
}

// Flash callbacks
void showMenuCurrent()   { showMenuWord(menuSel); }
void showSetCurrent()    { showTime(setHour,setMin,0); }  // dow not needed for set preview
void showColourPreview() { uint8_t s=activeColour; activeColour=colourSel; DateTime t=rtc.now(); showTime(t.hour(),t.minute(),t.dayOfTheWeek()); activeColour=s; }

// -------------------------------------------------------
// Hour-change check - fires explosion then redraws clock
// Call after reading RTC, before updating lastHour.
// Returns true if an explosion was fired.
// -------------------------------------------------------
bool checkHourChange(uint8_t h, uint8_t m, uint8_t dow) {
  if (lastHour!=255 && h!=lastHour) {
    Serial.print(F("Hour -> ")); Serial.println(h);
    anim_colourExplosion(1500);
    showTime(h,m,dow);
    return true;
  }
  return false;
}

// -------------------------------------------------------
// Mode transitions
// -------------------------------------------------------
void enterMenu() {
  rainbowMode=false;
  mode=MODE_MENU; menuSel=0;
  modeEnteredAt=lastFlash=millis(); flashOn=true;
  Serial.println(F("[MENU] UP/DOWN scroll, MID select"));
  showMenuWord(0);
}

void exitToClockMode() {
  rainbowMode=false;
  mode=MODE_CLOCK; lastMinute=255; lastHour=255;
  clearAll(); stripRGBW.show(); stripWS.show();
}

void enterMode1() {
  mode=MODE_1_COLOUR; colourBefore=activeColour; colourSel=activeColour;
  modeEnteredAt=lastFlash=millis(); flashOn=true;
  Serial.print(F("[MODE 1] Colour: ")); printColourName(colourSel); Serial.println();
  uint8_t s=activeColour; activeColour=colourSel;
  DateTime t=rtc.now(); showTime(t.hour(),t.minute(),t.dayOfTheWeek());
  activeColour=s;
}

void enterMode2() {
  rainbowMode=true; mode=MODE_2_RAINBOW;
  lastMinute=255; lastHour=255;
  rainbowOffset=0; rainbowLastTick=millis();
  Serial.println(F("[MODE 2] Rainbow clock"));
}

void enterMode3() {
  mode=MODE_3_COUNTDOWN; countdownStep=0; countdownLastStep=millis();
  Serial.println(F("[MODE 3] Countdown"));
  ColourRGB c=getPalette(activeColour);
  clearAll(); lightWordIdxRGB(pgm_read_byte(&countdownIdx[0]),c.r,c.g,c.b);
  stripRGBW.show(); stripWS.show();
}

void enterMode4() {
  mode=MODE_4_DEMO; demoStep=0;
  Serial.println(F("[MODE 4] Demo"));
  randomSeed(analogRead(0));
}

void enterMode5() {
  mode=MODE_5_NIGHT; lastMinute=255; lastHour=255;
  Serial.println(F("[MODE 5] Night mode"));
}

void enterMode6(uint8_t h, uint8_t m, uint8_t dow) {
  mode=MODE_6_SET_CLOCK; setHour=h; setMin=m; setDow=dow;
  modeEnteredAt=lastFlash=millis(); flashOn=true;
  Serial.println(F("[MODE 6] Set clock"));
  showTime(h,m,dow);
}

void acceptMode6() {
  DateTime now=rtc.now();
  rtc.adjust(DateTime(now.year(),now.month(),now.day(),setHour,setMin,0));
  Serial.print(F("[MODE 6] RTC: "));
  if(setHour<10) Serial.print('0'); Serial.print(setHour);
  Serial.print(':');
  if(setMin<10)  Serial.print('0'); Serial.println(setMin);
  exitToClockMode();
}

void adjustMinutes(int8_t delta) {
  int16_t m=(int16_t)setMin+delta;
  if(m<0)  { m+=60; setHour=(setHour==0)?23:setHour-1; if(setHour==23) setDow=(setDow==0)?6:setDow-1; }
  if(m>=60){ m-=60; setHour=(setHour==23)?0:setHour+1; if(setHour==0)  setDow=(setDow==6)?0:setDow+1; }
  setMin=(uint8_t)m;
}

// -------------------------------------------------------
// Setup
// -------------------------------------------------------
void setup() {
  Serial.begin(9600);
  Wire.begin();
  stripRGBW.begin(); stripRGBW.show();
  stripWS.begin();   stripWS.show();
  if(!rtc.begin()){ Serial.println(F("ERROR: no RTC")); while(true); }
  if(!rtc.isrunning()) Serial.println(F("WARN: RTC stopped"));
  initBtn(btnUp,BTN_UP); initBtn(btnMid,BTN_MID); initBtn(btnDn,BTN_DN);
  randomSeed(analogRead(0));
  Serial.println(F("Ready. Long-press D4 for menu."));
}

// -------------------------------------------------------
// Loop
// -------------------------------------------------------
void loop() {
  uint32_t now=millis();
  uint8_t evUp=pollBtn(btnUp,BTN_UP), evMid=pollBtn(btnMid,BTN_MID), evDn=pollBtn(btnDn,BTN_DN);

  // ==============================================================
  if (mode==MODE_CLOCK) {
  // ==============================================================
    if(evMid==2){ enterMenu(); return; }
    DateTime t=rtc.now(); uint8_t h=t.hour(), m=t.minute(), dow=t.dayOfTheWeek();
    checkHourChange(h,m,dow);
    lastHour=h;
    if(m!=lastMinute){ lastMinute=m; showTime(h,m,dow); }

  // ==============================================================
  } else if (mode==MODE_MENU) {
  // ==============================================================
    if(now-modeEnteredAt>=TIMEOUT_MS){ Serial.println(F("[MENU] timeout")); exitToClockMode(); return; }
    if(evUp==1){ menuSel=(menuSel==0)?NUM_MENU_MODES-1:menuSel-1; modeEnteredAt=now; flashOn=true; showMenuWord(menuSel); lastFlash=now; }
    if(evDn==1){ menuSel=(menuSel+1)%NUM_MENU_MODES; modeEnteredAt=now; flashOn=true; showMenuWord(menuSel); lastFlash=now; }
    if(evMid==1){
      Mode sel=(Mode)pgm_read_byte(&menuModes[menuSel]);
      DateTime t=rtc.now();
      switch(sel){
        case MODE_1_COLOUR:   enterMode1(); break;
        case MODE_2_RAINBOW:  enterMode2(); break;
        case MODE_3_COUNTDOWN:enterMode3(); break;
        case MODE_4_DEMO:     enterMode4(); break;
        case MODE_5_NIGHT:    enterMode5(); break;
        case MODE_6_SET_CLOCK:enterMode6(t.hour(),t.minute(),t.dayOfTheWeek()); break;
        default: exitToClockMode(); break;
      }
      return;
    }
    tickFlash(now,showMenuCurrent);

  // ==============================================================
  } else if (mode==MODE_1_COLOUR) {
  // ==============================================================
    if(now-modeEnteredAt>=TIMEOUT_MS){ activeColour=colourBefore; Serial.println(F("[1] timeout")); exitToClockMode(); return; }
    if(evUp==1){ colourSel=(colourSel==0)?NUM_COLOURS-1:colourSel-1; modeEnteredAt=now; Serial.print(F("[1] ")); printColourName(colourSel); Serial.println(); flashOn=true; showColourPreview(); lastFlash=now; }
    if(evDn==1){ colourSel=(colourSel+1)%NUM_COLOURS;               modeEnteredAt=now; Serial.print(F("[1] ")); printColourName(colourSel); Serial.println(); flashOn=true; showColourPreview(); lastFlash=now; }
    if(evMid==1){ activeColour=colourSel; Serial.print(F("[1] Accepted: ")); printColourName(activeColour); Serial.println(); exitToClockMode(); return; }
    tickFlash(now,showColourPreview);

  // ==============================================================
  } else if (mode==MODE_2_RAINBOW) {
  // ==============================================================
    if(evMid==2){ rainbowMode=false; enterMenu(); return; }
    DateTime t=rtc.now(); uint8_t h=t.hour(), m=t.minute(), dow=t.dayOfTheWeek();
    bool exploded=checkHourChange(h,m,dow);
    lastHour=h;
    if(now-rainbowLastTick>=80){
      rainbowLastTick=now; rainbowOffset+=2;
      if(!exploded){ lastMinute=m; showTime(h,m,dow); }
    }

  // ==============================================================
  } else if (mode==MODE_3_COUNTDOWN) {
  // ==============================================================
    if(now-countdownLastStep>=1000){
      countdownLastStep=now; countdownStep++;
      if(countdownStep>=COUNTDOWN_STEPS){ clearAll(); stripRGBW.show(); stripWS.show(); Serial.println(F("[3] done")); exitToClockMode(); }
      else { ColourRGB c=getPalette(activeColour); clearAll(); lightWordIdxRGB(pgm_read_byte(&countdownIdx[countdownStep]),c.r,c.g,c.b); stripRGBW.show(); stripWS.show(); }
    }

  // ==============================================================
  } else if (mode==MODE_4_DEMO) {
  // ==============================================================
    Serial.print(F("[4] step ")); Serial.println(demoStep);
    switch(demoStep){
      case 0: anim_rainbowSwipeUp();            break;
      case 1: anim_swipeRightGreen();           break;
      case 2: anim_colourExplosion(DEMO_STEP_MS); break;
      case 3: anim_rainbowSpiral(DEMO_STEP_MS);   break;
      case 4: anim_meteorShower(DEMO_STEP_MS);    break;
      case 5: anim_twinkleStars(DEMO_STEP_MS);    break;
      case 6: anim_colourChase(DEMO_STEP_MS);     break;
    }
    clearAll(); stripRGBW.show(); stripWS.show();
    demoStep++;
    if(demoStep>=NUM_DEMO_STEPS){ Serial.println(F("[4] done")); exitToClockMode(); }

  // ==============================================================
  } else if (mode==MODE_5_NIGHT) {
  // ==============================================================
    if(evMid==2){ enterMenu(); return; }
    DateTime t=rtc.now(); uint8_t h=t.hour(), m=t.minute(), dow=t.dayOfTheWeek();
    bool nightTime=(h>=22||h<7);
    if(nightTime){
      // Blank display - check every minute so we catch 07:00 wake-up
      if(m!=lastMinute){ lastMinute=m; clearAll(); stripRGBW.show(); stripWS.show(); }
    } else {
      // Active hours - behave like normal clock with hour explosion
      checkHourChange(h,m,dow);
      lastHour=h;
      if(m!=lastMinute){ lastMinute=m; showTime(h,m,dow); }
    }

  // ==============================================================
  } else if (mode==MODE_6_SET_CLOCK) {
  // ==============================================================
    if(now-modeEnteredAt>=TIMEOUT_MS){ Serial.println(F("[6] timeout")); exitToClockMode(); return; }
    if(evUp==1){ adjustMinutes(+1); modeEnteredAt=now; flashOn=true; showTime(setHour,setMin,setDow); lastFlash=now; }
    if(evDn==1){ adjustMinutes(-1); modeEnteredAt=now; flashOn=true; showTime(setHour,setMin,setDow); lastFlash=now; }
    if(evMid==1){ acceptMode6(); return; }
    tickFlash(now,showSetCurrent);
  }
}
