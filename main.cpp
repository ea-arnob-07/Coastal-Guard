#include <GL/gl.h>
#include <GL/glut.h>
#include <cstdlib>

/*
Coastal Guard: An Interactive Coastal City and Flood
Protection System
*/

const float WORLD_W = 1600.0f;
const float WORLD_H = 900.0f;
const float PI_F = 3.1415926535f;
const float TWO_PI_F = 6.2831853070f;

struct Color {
  float r, g, b, a;
};
struct Cloud {
  float x, y, scale, speed, depth;
};
struct Bird {
  float x, y, scale, speed, phase;
  int direction;
};
struct Vehicle {
  float x, y, scale, speed;
  int direction, type;
  float bodyR, bodyG, bodyB;
};
struct Person {
  float x, y, scale, speed, phase;
  int direction, layer, style;
  float shirtR, shirtG, shirtB;
};
struct Boat {
  float x, y, scale, speed, phase;
  int direction, type;
};

Cloud clouds[7];
Bird birds[18];
Vehicle vehicles[10];
Person people[18];
Boat boats[5];

const int ACTIVE_CLOUDS = 7;
const int ACTIVE_BIRDS = 10;
const int ACTIVE_VEHICLES = 10;
const int ACTIVE_PEOPLE = 12;
const int ACTIVE_BOATS = 3;

int windowWidth = 1280, windowHeight = 720;
int isFullScreen = 1, isPaused = 0, showHelp = 1, showTitle = 0;
int autoDayNight = 0, trafficEnabled = 1, boatsEnabled = 1, peopleEnabled = 1;
int stormMode = 0, rainMode = 0, surgeMode = 0, titleFrames = 0;
int trafficSignalState = 0;   /* 0 = green, 1 = yellow, 2 = red */
int trafficManualControl = 1; /* user can set light with 1,2,3 */
float trafficSignalTimer = 0.0f;
float globalTime = 0.0f, animationSpeed = 1.0f;
float dayPhase = 0.48f, targetDayPhase = 0.48f;
float stormIntensity = 0.0f, targetStormIntensity = 0.0f;
float rainIntensity = 0.0f, targetRainIntensity = 0.0f;
float surgeLevel = 0.0f, targetSurgeLevel = 0.0f;
float wavePhase = 0.0f, windPhase = 0.0f, windStrength = 0.25f;
float lightningFlash = 0.0f, lightningTimer = 0.0f;
float cameraShake = 0.0f, starTwinkle = 0.0f;
float wheelAngle = 0.0f, towerBladeAngle = 0.0f, manualVehicleShift = 0.0f;
float horizonShipX[3] = {170.0f, 980.0f, 1710.0f};
float horizonShipSpeed[3] = {17.0f, -13.0f, -11.0f};
unsigned int randomState = 9328471u;
float vehicleWheelRot[10] = {0.0f};
float vehicleActualMove[10] = {0.0f};

/* ============================================================
   MATH HELPERS
   ============================================================ */
float absoluteValue(float v) { return v < 0.0f ? -v : v; }
float minimumValue(float a, float b) { return a < b ? a : b; }
float maximumValue(float a, float b) { return a > b ? a : b; }
float clampValue(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}
float lerpValue(float a, float b, float t) { return a + (b - a) * t; }

float smoothStep(float e0, float e1, float x) {
  float t = clampValue((x - e0) / (e1 - e0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float wrapAngle(float a) {
  while (a > PI_F)
    a -= TWO_PI_F;
  while (a < -PI_F)
    a += TWO_PI_F;
  return a;
}

float fastSin(float a) {
  float x = wrapAngle(a);
  float x2 = x * x, x3 = x2 * x, x5 = x3 * x2, x7 = x5 * x2;
  return x - x3 / 6.0f + x5 / 120.0f - x7 / 5040.0f;
}
float fastCos(float a) { return fastSin(a + PI_F * 0.5f); }

float triangleWave(float v) {
  while (v < 0.0f)
    v += 1.0f;
  while (v >= 1.0f)
    v -= 1.0f;
  return v < 0.5f ? v * 2.0f : 2.0f - v * 2.0f;
}

unsigned int nextRandom() {
  randomState = randomState * 1664525u + 1013904223u;
  return randomState;
}
float random01() { return (float)(nextRandom() & 0x00FFFFFFu) / 16777215.0f; }

float deterministicNoise(int index) {
  unsigned int x = (unsigned int)(index * 9781 + 6271);
  x = x * 1664525u + 1013904223u;
  x ^= x >> 13;
  x *= 1274126177u;
  return (float)(x & 0x00FFFFFFu) / 16777215.0f;
}

/* ============================================================
   COLOR HELPERS
   ============================================================ */
Color makeColor(float r, float g, float b, float a) {
  Color c;
  c.r = r;
  c.g = g;
  c.b = b;
  c.a = a;
  return c;
}
Color blendColor(Color a, Color b, float t) {
  Color c;
  c.r = lerpValue(a.r, b.r, t);
  c.g = lerpValue(a.g, b.g, t);
  c.b = lerpValue(a.b, b.b, t);
  c.a = lerpValue(a.a, b.a, t);
  return c;
}
Color multiplyColor(Color c, float f) {
  c.r = clampValue(c.r * f, 0.0f, 1.0f);
  c.g = clampValue(c.g * f, 0.0f, 1.0f);
  c.b = clampValue(c.b * f, 0.0f, 1.0f);
  return c;
}
void useColor(Color c) { glColor4f(c.r, c.g, c.b, c.a); }

/* ============================================================
   TIME / ATMOSPHERE HELPERS
   ============================================================ */
float getDaylight() {
  float solar = fastSin(dayPhase * TWO_PI_F - PI_F * 0.5f);
  return clampValue((solar + 0.20f) / 1.20f, 0.0f, 1.0f);
}
float getNightAmount() { return 1.0f - getDaylight(); }

float getSunsetAmount() {
  float dawn =
      clampValue(1.0f - absoluteValue(dayPhase - 0.25f) / 0.10f, 0.0f, 1.0f);
  float dusk =
      clampValue(1.0f - absoluteValue(dayPhase - 0.75f) / 0.12f, 0.0f, 1.0f);
  return maximumValue(dawn, dusk);
}

float approachValue(float cur, float tgt, float amt) {
  if (cur < tgt) {
    cur += amt;
    if (cur > tgt)
      cur = tgt;
  } else if (cur > tgt) {
    cur -= amt;
    if (cur < tgt)
      cur = tgt;
  }
  return cur;
}

/* ============================================================
   PRIMITIVE DRAWING
   ============================================================ */
void drawQuad(float x1, float y1, float x2, float y2, Color c) {
  useColor(c);
  glBegin(GL_QUADS);
  glVertex2f(x1, y1);
  glVertex2f(x2, y1);
  glVertex2f(x2, y2);
  glVertex2f(x1, y2);
  glEnd();
}

void drawGradientQuad(float x1, float y1, float x2, float y2, Color bot,
                      Color top) {
  glBegin(GL_QUADS);
  useColor(bot);
  glVertex2f(x1, y1);
  glVertex2f(x2, y1);
  useColor(top);
  glVertex2f(x2, y2);
  glVertex2f(x1, y2);
  glEnd();
}

void drawTriangle(float x1, float y1, float x2, float y2, float x3, float y3,
                  Color c) {
  useColor(c);
  glBegin(GL_TRIANGLES);
  glVertex2f(x1, y1);
  glVertex2f(x2, y2);
  glVertex2f(x3, y3);
  glEnd();
}

void drawPolygon(const float *pts, int n, Color c) {
  useColor(c);
  glBegin(GL_POLYGON);
  for (int i = 0; i < n; ++i)
    glVertex2f(pts[i * 2], pts[i * 2 + 1]);
  glEnd();
}

void drawLine(float x1, float y1, float x2, float y2, float w, Color c) {
  glLineWidth(w);
  useColor(c);
  glBegin(GL_LINES);
  glVertex2f(x1, y1);
  glVertex2f(x2, y2);
  glEnd();
}

void drawPolyline(const float *pts, int n, float w, Color c) {
  glLineWidth(w);
  useColor(c);
  glBegin(GL_LINE_STRIP);
  for (int i = 0; i < n; ++i)
    glVertex2f(pts[i * 2], pts[i * 2 + 1]);
  glEnd();
}

void drawFilledCircle(float cx, float cy, float r, Color c, int segs) {
  useColor(c);
  glBegin(GL_POLYGON);
  for (int i = 0; i < segs; ++i) {
    float a = TWO_PI_F * (float)i / (float)segs;
    glVertex2f(cx + fastCos(a) * r, cy + fastSin(a) * r);
  }
  glEnd();
}

void drawCircleOutline(float cx, float cy, float r, float w, Color c,
                       int segs) {
  glLineWidth(w);
  useColor(c);
  glBegin(GL_LINE_LOOP);
  for (int i = 0; i < segs; ++i) {
    float a = TWO_PI_F * (float)i / (float)segs;
    glVertex2f(cx + fastCos(a) * r, cy + fastSin(a) * r);
  }
  glEnd();
}

void drawFilledEllipse(float cx, float cy, float rx, float ry, Color c,
                       int segs) {
  useColor(c);
  glBegin(GL_POLYGON);
  for (int i = 0; i < segs; ++i) {
    float a = TWO_PI_F * (float)i / (float)segs;
    glVertex2f(cx + fastCos(a) * rx, cy + fastSin(a) * ry);
  }
  glEnd();
}

void drawEllipseOutline(float cx, float cy, float rx, float ry, float w,
                        Color c, int segs) {
  glLineWidth(w);
  useColor(c);
  glBegin(GL_LINE_LOOP);
  for (int i = 0; i < segs; ++i) {
    float a = TWO_PI_F * (float)i / (float)segs;
    glVertex2f(cx + fastCos(a) * rx, cy + fastSin(a) * ry);
  }
  glEnd();
}

void drawRoundedPanel(float x, float y, float w, float h, float r, Color c) {
  drawQuad(x + r, y, x + w - r, y + h, c);
  drawQuad(x, y + r, x + w, y + h - r, c);
  drawFilledCircle(x + r, y + r, r, c, 24);
  drawFilledCircle(x + w - r, y + r, r, c, 24);
  drawFilledCircle(x + r, y + h - r, r, c, 24);
  drawFilledCircle(x + w - r, y + h - r, r, c, 24);
}

void drawText(float x, float y, void *font, const char *text, Color c) {
  useColor(c);
  glRasterPos2f(x, y);
  for (int i = 0; text[i] != '\0'; ++i)
    glutBitmapCharacter(font, text[i]);
}

int textLength(const char *t) {
  int n = 0;
  while (t[n] != '\0')
    ++n;
  return n;
}

void drawCenteredText(float cx, float y, void *font, const char *text, float aw,
                      Color c) {
  drawText(cx - (float)textLength(text) * aw * 0.5f, y, font, text, c);
}

/* ============================================================
   SKY GRADIENT  — 80-strip multi-layer
   ============================================================ */
void drawSkyGradient() {
  float daylight = getDaylight(), sunset = getSunsetAmount();

  Color nightBot = makeColor(0.045f, 0.068f, 0.145f, 1.0f);
  Color nightTop = makeColor(0.008f, 0.016f, 0.058f, 1.0f);
  Color dayBot = makeColor(0.52f, 0.80f, 0.96f, 1.0f);
  Color dayTop = makeColor(0.08f, 0.38f, 0.72f, 1.0f);
  Color sunBot = makeColor(1.00f, 0.42f, 0.18f, 1.0f);
  Color sunMid = makeColor(0.72f, 0.26f, 0.46f, 1.0f);
  Color sunTop = makeColor(0.22f, 0.18f, 0.44f, 1.0f);
  Color stBot = makeColor(0.20f, 0.27f, 0.32f, 1.0f);
  Color stTop = makeColor(0.05f, 0.09f, 0.13f, 1.0f);

  Color bot = blendColor(nightBot, dayBot, daylight);
  Color top = blendColor(nightTop, dayTop, daylight);
  bot = blendColor(bot, sunBot, sunset * 0.85f);
  top = blendColor(top, sunTop, sunset * 0.70f);
  bot = blendColor(bot, stBot, stormIntensity * 0.88f);
  top = blendColor(top, stTop, stormIntensity * 0.92f);

  if (lightningFlash > 0.0f) {
    Color fl = makeColor(0.80f, 0.88f, 1.0f, 1.0f);
    bot = blendColor(bot, fl, lightningFlash * 0.72f);
    top = blendColor(top, fl, lightningFlash * 0.52f);
  }

  const int strips = 80;
  for (int i = 0; i < strips; ++i) {
    float t1 = (float)i / (float)strips;
    float t2 = (float)(i + 1) / (float)strips;
    float y1 = 430.0f + t1 * 470.0f;
    float y2 = 430.0f + t2 * 470.0f;
    Color c1 = blendColor(bot, top, t1);
    Color c2 = blendColor(bot, top, t2);
    /* golden horizon band during sunset */
    if (t1 < 0.35f) {
      float mf = (0.35f - t1) / 0.35f;
      c1 = blendColor(c1, sunMid, sunset * mf * 0.55f);
    }
    if (t2 < 0.35f) {
      float mf = (0.35f - t2) / 0.35f;
      c2 = blendColor(c2, sunMid, sunset * mf * 0.55f);
    }
    drawGradientQuad(0.0f, y1, WORLD_W, y2, c1, c2);
  }
  /* horizon glow */
  float ha = daylight * 0.09f + stormIntensity * 0.07f;
  Color hc = blendColor(makeColor(0.74f, 0.88f, 0.95f, ha),
                        makeColor(0.90f, 0.65f, 0.40f, ha * 1.4f), sunset);
  drawGradientQuad(0.0f, 430.0f, WORLD_W, 480.0f,
                   makeColor(hc.r, hc.g, hc.b, 0.0f), hc);
}

/* ============================================================
   STARS + MILKY WAY
   ============================================================ */
void drawStars() {
  float night = getNightAmount();
  float alpha = clampValue(night * (1.0f - stormIntensity * 0.85f), 0.0f, 1.0f);
  if (alpha < 0.02f)
    return;

  /* main stars */
  for (int i = 0; i < 130; ++i) {
    float x = deterministicNoise(i * 3 + 1) * WORLD_W;
    float y = 520.0f + deterministicNoise(i * 3 + 2) * 360.0f;
    float sz = 0.8f + deterministicNoise(i * 3 + 3) * 2.2f;
    float ts = 1.0f + deterministicNoise(i + 200) * 1.8f;
    float blink = 0.52f + 0.48f * fastSin(starTwinkle * ts + (float)i);
    Color c = makeColor(0.88f + deterministicNoise(i * 2 + 77) * 0.12f,
                        0.90f + deterministicNoise(i * 2 + 78) * 0.08f,
                        0.96f + deterministicNoise(i * 2 + 79) * 0.04f,
                        alpha * clampValue(blink, 0.18f, 1.0f));
    drawFilledCircle(x, y, sz, c, 10);
    /* cross-glint on bright stars */
    if (sz > 2.2f) {
      drawLine(x - sz * 2.2f, y, x + sz * 2.2f, y, 1.0f, c);
      drawLine(x, y - sz * 2.2f, x, y + sz * 2.2f, 1.0f, c);
    }
  }
  /* Milky Way band */
  float mwa = alpha * 0.28f;
  if (mwa > 0.01f) {
    for (int i = 0; i < 160; ++i) {
      float t = (float)i / 160.0f;
      float bx = t * WORLD_W;
      float by = 560.0f + t * 140.0f + deterministicNoise(i + 500) * 55.0f;
      float bs = 0.4f + deterministicNoise(i + 600) * 0.7f;
      Color mc = makeColor(0.80f, 0.84f, 0.96f,
                           mwa * (0.5f + deterministicNoise(i + 700) * 0.5f));
      drawFilledCircle(bx, by, bs, mc, 8);
    }
  }
}

/* ============================================================
   SUN + MOON
   ============================================================ */
void drawSunAndMoon() {
  float daylight = getDaylight(), night = 1.0f - daylight;
  float angle = dayPhase * TWO_PI_F - PI_F;
  float sunX = WORLD_W * 0.5f + fastCos(angle) * 600.0f;
  float sunY = 786.0f + fastSin(angle) * 126.0f;
  float moonX = WORLD_W * 0.5f + fastCos(angle + PI_F) * 600.0f;
  float moonY = 786.0f + fastSin(angle + PI_F) * 126.0f;

  /* --- SUN --- */
  float sunVisibility = smoothStep(0.16f, 0.34f, daylight);
  float sunAlpha =
      clampValue((0.16f + daylight * 0.84f) * sunVisibility, 0.0f, 1.0f);
  if (sunAlpha > 0.02f && sunY > 450.0f) {
    /* soft corona rings */
    for (int ring = 12; ring >= 1; --ring) {
      float r = 34.0f + (float)ring * 11.0f;
      float a = sunAlpha * 0.013f * (float)(13 - ring);
      drawFilledCircle(sunX, sunY, r, makeColor(1.0f, 0.76f, 0.22f, a), 48);
    }
    drawFilledCircle(sunX, sunY, 38.0f, makeColor(1.0f, 0.88f, 0.30f, sunAlpha),
                     56);
    /* limb brightening highlight */
    drawFilledCircle(sunX - 8.0f, sunY + 9.0f, 22.0f,
                     makeColor(1.0f, 0.97f, 0.75f, sunAlpha * 0.60f), 40);
    /* rays */
    float rayA =
        sunAlpha * (0.12f + daylight * 0.10f) * (1.0f - stormIntensity);
    if (rayA > 0.01f) {
      for (int ray = 0; ray < 8; ++ray) {
        float ra = (float)ray * TWO_PI_F / 8.0f;
        float outerR = 88.0f + fastSin((float)ray * 0.7f) * 14.0f;
        float hw = 0.08f;
        drawTriangle(
            sunX + fastCos(ra - hw) * 42.0f, sunY + fastSin(ra - hw) * 42.0f,
            sunX + fastCos(ra + hw) * 42.0f, sunY + fastSin(ra + hw) * 42.0f,
            sunX + fastCos(ra) * outerR, sunY + fastSin(ra) * outerR,
            makeColor(1.0f, 0.88f, 0.42f, rayA));
      }
    }
  }

  /* --- MOON --- */
  float moonVisibility = smoothStep(0.22f, 0.40f, night);
  float moonAlpha =
      clampValue((0.14f + night * 0.86f) * moonVisibility, 0.0f, 1.0f);
  if (moonAlpha > 0.02f && moonY > 450.0f) {
    for (int ring = 8; ring >= 1; --ring) {
      float r = 30.0f + (float)ring * 10.0f;
      drawFilledCircle(moonX, moonY, r,
                       makeColor(0.68f, 0.80f, 1.0f, moonAlpha * 0.020f), 44);
    }
    drawFilledCircle(moonX, moonY, 33.0f,
                     blendColor(makeColor(0.82f, 0.84f, 0.78f, 1.0f),
                                makeColor(0.96f, 0.94f, 0.86f, 1.0f), night),
                     54);
    /* shadow occlusion — crescent */
    drawFilledCircle(moonX + 12.0f, moonY + 8.0f, 30.0f,
                     makeColor(0.07f, 0.10f, 0.18f, moonAlpha), 48);
    /* surface craters */
    drawFilledCircle(moonX - 10.0f, moonY + 8.0f, 3.8f,
                     makeColor(0.68f, 0.72f, 0.77f, moonAlpha * 0.55f), 18);
    drawFilledCircle(moonX - 16.0f, moonY - 9.0f, 5.2f,
                     makeColor(0.66f, 0.70f, 0.76f, moonAlpha * 0.42f), 18);
    drawFilledCircle(moonX - 5.0f, moonY - 2.0f, 2.5f,
                     makeColor(0.70f, 0.74f, 0.80f, moonAlpha * 0.35f), 14);
    drawFilledCircle(moonX - 20.0f, moonY + 2.0f, 1.8f,
                     makeColor(0.65f, 0.69f, 0.75f, moonAlpha * 0.30f), 12);
  }
}

/* ============================================================
   CLOUDS
   ============================================================ */
void drawCloudShape(float x, float y, float scale, float depth,
                    float localStorm) {
  float daylight = getDaylight();
  Color bright = blendColor(makeColor(0.72f, 0.78f, 0.86f, 0.84f),
                            makeColor(0.98f, 0.99f, 1.00f, 0.94f), daylight);
  Color hi = blendColor(makeColor(0.60f, 0.68f, 0.78f, 0.50f),
                        makeColor(1.00f, 1.00f, 1.00f, 0.60f), daylight);
  Color shadow = blendColor(makeColor(0.33f, 0.39f, 0.50f, 0.70f),
                            makeColor(0.68f, 0.76f, 0.82f, 0.68f), daylight);

  Color stC = makeColor(0.17f, 0.22f, 0.27f, 0.97f);
  Color stS = makeColor(0.09f, 0.12f, 0.16f, 0.96f);
  float amt = clampValue(stormIntensity * 0.90f + localStorm, 0.0f, 1.0f);
  bright = blendColor(bright, stC, amt);
  shadow = blendColor(shadow, stS, amt);
  hi = blendColor(hi, stS, amt * 0.6f);

  bright.a *= depth;
  shadow.a *= depth;
  hi.a *= depth;

  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef(scale, scale, 1.0f);

  /* shadow base */
  drawFilledEllipse(0.0f, -14.0f, 82.0f, 22.0f, shadow, 36);
  /* body puffs */
  drawFilledEllipse(-50.0f, 2.0f, 45.0f, 30.0f, bright, 32);
  drawFilledEllipse(-15.0f, 16.0f, 56.0f, 42.0f, bright, 36);
  drawFilledEllipse(34.0f, 11.0f, 50.0f, 36.0f, bright, 34);
  drawFilledEllipse(72.0f, -1.0f, 38.0f, 27.0f, bright, 30);
  drawFilledEllipse(3.0f, -6.0f, 100.0f, 30.0f, bright, 38);
  drawFilledEllipse(-30.0f, 10.0f, 32.0f, 22.0f, bright, 28);
  drawFilledEllipse(55.0f, 14.0f, 28.0f, 20.0f, bright, 26);
  /* highlights */
  drawFilledEllipse(-20.0f, 24.0f, 38.0f, 18.0f, hi, 28);
  drawFilledEllipse(28.0f, 22.0f, 34.0f, 16.0f, hi, 26);
  /* storm anvil base */
  if (amt > 0.65f)
    drawFilledEllipse(-22.0f, -18.0f, 92.0f, 18.0f, stS, 36);

  glPopMatrix();
}

void drawClouds() {
  for (int i = 0; i < ACTIVE_CLOUDS; ++i) {
    float extra = (stormMode && i < 4) ? (0.12f + 0.06f * (float)i) : 0.0f;
    drawCloudShape(clouds[i].x, clouds[i].y, clouds[i].scale, clouds[i].depth,
                   extra);
  }
}

/* ============================================================
   BIRDS
   ============================================================ */
void drawBirdShape(float x, float y, float scale, float wing, int dir,
                   Color c) {
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef((float)dir * scale, scale, 1.0f);
  float lift = 5.0f + wing * 7.0f;
  float lw[6] = {-1.0f, 0.0f, -15.0f, lift, -27.0f, 1.0f};
  float rw[6] = {1.0f, 0.0f, 15.0f, lift, 27.0f, 1.0f};
  drawPolyline(lw, 3, 2.3f, c);
  drawPolyline(rw, 3, 2.3f, c);
  drawFilledEllipse(0.0f, -1.5f, 4.5f, 2.6f, c, 16);
  glPopMatrix();
}

void drawBirds() {
  float daylight = getDaylight();
  Color bc = blendColor(makeColor(0.04f, 0.05f, 0.08f, 0.92f),
                        makeColor(0.10f, 0.12f, 0.15f, 0.92f), daylight);
  bc.a *= (1.0f - stormIntensity * 0.35f);
  for (int i = 0; i < ACTIVE_BIRDS; ++i) {
    float wing = fastSin(globalTime * 5.0f + birds[i].phase);
    float gustY =
        stormIntensity * fastSin(globalTime * 2.2f + birds[i].phase) * 8.0f;
    drawBirdShape(birds[i].x, birds[i].y + gustY, birds[i].scale, wing,
                  birds[i].direction, bc);
  }
}

/* ============================================================
   LIGHTNING
   ============================================================ */
void drawLightning() {
  if (lightningFlash < 0.10f)
    return;
  float x = 1050.0f, y = 820.0f;
  Color out = makeColor(0.70f, 0.82f, 1.0f, lightningFlash * 0.85f);
  Color inn = makeColor(0.95f, 0.98f, 1.0f, lightningFlash);
  float mb[16] = {x,         y,          x - 34.0f, y - 72.0f,
                  x - 7.0f,  y - 69.0f,  x - 58.0f, y - 152.0f,
                  x - 20.0f, y - 145.0f, x - 78.0f, y - 240.0f,
                  x - 42.0f, y - 228.0f, x - 96.0f, y - 322.0f};
  drawPolyline(mb, 8, 8.0f, out);
  drawPolyline(mb, 8, 2.8f, inn);
  float b1[8] = {x - 34.0f,  y - 72.0f,  x - 98.0f,  y - 104.0f,
                 x - 120.0f, y - 148.0f, x - 160.0f, y - 168.0f};
  float b2[8] = {x - 58.0f, y - 152.0f, x + 4.0f,  y - 184.0f,
                 x + 30.0f, y - 225.0f, x + 75.0f, y - 244.0f};
  drawPolyline(b1, 4, 3.0f, out);
  drawPolyline(b1, 4, 1.2f, inn);
  drawPolyline(b2, 4, 3.0f, out);
  drawPolyline(b2, 4, 1.2f, inn);
}

/* ============================================================
   DISTANT HILLS
   ============================================================ */
void drawDistantHills() {
  float d = getDaylight();
  Color hf = blendColor(makeColor(0.08f, 0.12f, 0.18f, 1.0f),
                        makeColor(0.35f, 0.56f, 0.45f, 1.0f), d);
  Color hm = blendColor(makeColor(0.06f, 0.10f, 0.14f, 1.0f),
                        makeColor(0.25f, 0.48f, 0.36f, 1.0f), d);
  Color hn = blendColor(makeColor(0.04f, 0.08f, 0.11f, 1.0f),
                        makeColor(0.18f, 0.40f, 0.29f, 1.0f), d);
  hf = blendColor(hf, makeColor(0.14f, 0.17f, 0.18f, 1.0f),
                  stormIntensity * 0.75f);
  hm = blendColor(hm, makeColor(0.10f, 0.13f, 0.13f, 1.0f),
                  stormIntensity * 0.75f);
  hn = blendColor(hn, makeColor(0.07f, 0.10f, 0.10f, 1.0f),
                  stormIntensity * 0.75f);

  /* taller layered mountains, only partially visible behind the skyline */
  float fp[] = {0.0f,    445.0f, 0.0f,    562.0f, 120.0f,  640.0f,
                245.0f,  566.0f, 385.0f,  676.0f, 525.0f,  590.0f,
                680.0f,  658.0f, 828.0f,  574.0f, 965.0f,  666.0f,
                1110.0f, 586.0f, 1260.0f, 648.0f, 1410.0f, 574.0f,
                1545.0f, 630.0f, 1600.0f, 596.0f, 1600.0f, 445.0f};
  drawPolygon(fp, 15, hf);

  float mp[] = {0.0f,    440.0f, 0.0f,    526.0f, 104.0f,  595.0f,
                228.0f,  532.0f, 350.0f,  610.0f, 490.0f,  544.0f,
                620.0f,  614.0f, 760.0f,  536.0f, 898.0f,  620.0f,
                1044.0f, 542.0f, 1188.0f, 604.0f, 1322.0f, 538.0f,
                1464.0f, 596.0f, 1600.0f, 542.0f, 1600.0f, 440.0f};
  drawPolygon(mp, 16, hm);

  float np[] = {0.0f,    435.0f,  0.0f,    492.0f,  86.0f,  550.0f,  188.0f,
                496.0f,  306.0f,  560.0f,  430.0f,  502.0f, 554.0f,  560.0f,
                684.0f,  504.0f,  814.0f,  562.0f,  944.0f, 504.0f,  1078.0f,
                560.0f,  1208.0f, 506.0f,  1346.0f, 560.0f, 1482.0f, 503.0f,
                1600.0f, 548.0f,  1600.0f, 435.0f};
  drawPolygon(np, 16, hn);
}

/* ============================================================
   BUILDINGS
   ============================================================ */
Color buildingBaseColor(int style, float d) {
  /* modern coastal palette: clean stone, cool concrete and glass-friendly tones
   */
  Color dc[6] = {makeColor(0.91f, 0.93f, 0.92f, 1.0f),
                 makeColor(0.68f, 0.77f, 0.82f, 1.0f),
                 makeColor(0.90f, 0.82f, 0.68f, 1.0f),
                 makeColor(0.57f, 0.68f, 0.76f, 1.0f),
                 makeColor(0.82f, 0.87f, 0.86f, 1.0f),
                 makeColor(0.78f, 0.70f, 0.62f, 1.0f)};
  Color nc[6] = {makeColor(0.18f, 0.23f, 0.29f, 1.0f),
                 makeColor(0.10f, 0.18f, 0.27f, 1.0f),
                 makeColor(0.25f, 0.22f, 0.22f, 1.0f),
                 makeColor(0.08f, 0.16f, 0.24f, 1.0f),
                 makeColor(0.15f, 0.22f, 0.25f, 1.0f),
                 makeColor(0.22f, 0.19f, 0.18f, 1.0f)};
  return blendColor(nc[style % 6], dc[style % 6], d);
}

void drawWindow(float x, float y, float w, float h, float glow, int lit) {
  float d = getDaylight();
  Color glass = blendColor(makeColor(0.048f, 0.09f, 0.14f, 0.96f),
                           makeColor(0.18f, 0.44f, 0.58f, 0.90f), d);
  if (lit) {
    Color warm = makeColor(1.0f, 0.78f, 0.30f, 0.97f);
    Color cool = makeColor(0.70f, 0.88f, 1.0f, 0.75f);
    float wm = (float)((int)(x * 17.0f + y * 11.0f) % 3) / 2.0f;
    glass = blendColor(glass, blendColor(warm, cool, wm * 0.35f), glow);
  }
  drawQuad(x, y, x + w, y + h, makeColor(0.04f, 0.06f, 0.08f, 0.80f));
  drawQuad(x + 1.2f, y + 1.2f, x + w - 1.2f, y + h - 1.2f, glass);
  drawLine(x + w * 0.5f, y + 1.0f, x + w * 0.5f, y + h - 1.0f, 1.0f,
           makeColor(0.12f, 0.18f, 0.22f, 0.60f));
  drawLine(x + 1.0f, y + h * 0.55f, x + w - 1.0f, y + h * 0.55f, 1.0f,
           makeColor(0.12f, 0.18f, 0.22f, 0.50f));
}

void drawBalcony(float x, float y, float w, Color wall) {
  drawQuad(x, y, x + w, y + 4.0f, multiplyColor(wall, 0.62f));
  drawLine(x + 2.0f, y + 4.0f, x + w - 2.0f, y + 4.0f, 2.0f,
           makeColor(0.11f, 0.14f, 0.15f, 0.92f));
  for (int i = 0; i < 6; ++i) {
    float px = x + 4.0f + (float)i * (w - 8.0f) / 5.0f;
    drawLine(px, y + 4.0f, px, y + 13.0f, 1.0f,
             makeColor(0.11f, 0.14f, 0.15f, 0.85f));
  }
}

void drawRooftopDetails(float x, float top, float w, int style, Color wall) {
  Color dark = multiplyColor(wall, 0.54f);
  Color frame = makeColor(0.88f, 0.92f, 0.94f, 0.92f);
  Color green = blendColor(makeColor(0.08f, 0.19f, 0.12f, 1.0f),
                           makeColor(0.22f, 0.52f, 0.27f, 1.0f), getDaylight());

  if (style % 4 == 0) {
    /* flat roof with a light canopy and rooftop garden */
    drawQuad(x + 5.0f, top, x + w - 5.0f, top + 7.0f, dark);
    drawQuad(x + w * 0.18f, top + 7.0f, x + w * 0.82f, top + 12.0f, frame);
    for (int i = 0; i < 4; ++i) {
      float px = x + w * (0.24f + 0.17f * (float)i);
      drawFilledEllipse(px, top + 14.0f, 7.0f, 3.5f, green, 14);
    }
  } else if (style % 4 == 1) {
    /* angled glass crown with a slim antenna */
    Color crown = makeColor(0.16f, 0.42f, 0.58f, 0.94f);
    float rp[] = {x + w * 0.08f, top,         x + w * 0.92f, top,
                  x + w * 0.72f, top + 25.0f, x + w * 0.28f, top + 25.0f};
    drawPolygon(rp, 4, crown);
    drawLine(x + w * 0.18f, top + 4.0f, x + w * 0.82f, top + 4.0f, 2.0f, frame);
    drawLine(x + w * 0.50f, top + 25.0f, x + w * 0.50f, top + 48.0f, 1.8f,
             makeColor(0.14f, 0.17f, 0.20f, 1.0f));
  } else if (style % 4 == 2) {
    /* stepped roof and planted terrace */
    drawQuad(x + w * 0.08f, top, x + w * 0.92f, top + 7.0f, dark);
    drawQuad(x + w * 0.20f, top + 7.0f, x + w * 0.80f, top + 16.0f,
             multiplyColor(wall, 0.76f));
    for (int i = 0; i < 3; ++i) {
      float px = x + w * (0.30f + 0.20f * (float)i);
      drawFilledEllipse(px, top + 18.0f, 6.0f, 3.0f, green, 14);
    }
  } else {
    /* compact mechanical penthouse with modern railing */
    drawQuad(x + w * 0.22f, top, x + w * 0.78f, top + 18.0f, dark);
    drawQuad(x + w * 0.28f, top + 5.0f, x + w * 0.72f, top + 15.0f,
             makeColor(0.22f, 0.48f, 0.62f, 0.90f));
    drawLine(x + w * 0.12f, top + 21.0f, x + w * 0.88f, top + 21.0f, 1.4f,
             frame);
    for (int i = 0; i < 5; ++i) {
      float px = x + w * (0.18f + 0.16f * (float)i);
      drawLine(px, top + 9.0f, px, top + 21.0f, 1.0f, frame);
    }
    drawLine(x + w * 0.50f, top + 18.0f, x + w * 0.50f, top + 37.0f, 1.8f,
             dark);
  }
}

void drawBuilding(float x, float baseY, float w, float h, int floors, int cols,
                  int style, int seed) {
  float d = getDaylight(), night = 1.0f - d;
  Color wall = buildingBaseColor(style, d);
  wall = blendColor(wall, makeColor(0.16f, 0.19f, 0.22f, 1.0f),
                    stormIntensity * 0.54f);
  Color side = multiplyColor(wall, 0.66f);
  Color topF = multiplyColor(wall, 1.08f);
  Color frame = blendColor(makeColor(0.38f, 0.43f, 0.47f, 1.0f),
                           makeColor(0.93f, 0.95f, 0.94f, 1.0f), d);
  Color glass = blendColor(makeColor(0.035f, 0.10f, 0.18f, 1.0f),
                           makeColor(0.16f, 0.48f, 0.66f, 1.0f), d);
  Color accent[4] = {makeColor(0.12f, 0.48f, 0.67f, 1.0f),
                     makeColor(0.76f, 0.57f, 0.34f, 1.0f),
                     makeColor(0.34f, 0.57f, 0.48f, 1.0f),
                     makeColor(0.46f, 0.38f, 0.64f, 1.0f)};
  float depth = maximumValue(8.0f, w * 0.09f);
  int uniformFacade = (seed == 1 || seed == 4 || seed == 8);

  /* subtle 3D side and top faces */
  float sp[] = {x + w,         baseY,
                x + w + depth, baseY + depth * 0.42f,
                x + w + depth, baseY + h + depth * 0.42f,
                x + w,         baseY + h};
  drawPolygon(sp, 4, side);
  float tp[] = {x,
                baseY + h,
                x + depth,
                baseY + h + depth * 0.42f,
                x + w + depth,
                baseY + h + depth * 0.42f,
                x + w,
                baseY + h};
  drawPolygon(tp, 4, topF);
  drawQuad(x, baseY, x + w, baseY + h, wall);

  /* clean structural frame */
  drawQuad(x, baseY, x + 5.0f, baseY + h, frame);
  drawQuad(x + w - 5.0f, baseY, x + w, baseY + h, multiplyColor(frame, 0.72f));
  drawQuad(x, baseY + h - 6.0f, x + w, baseY + h, frame);

  /* modern glass feature strip changes with style */
  if (style % 3 == 0) {
    float gx = x + w * 0.35f, gw = w * 0.30f;
    drawQuad(gx, baseY + 9.0f, gx + gw, baseY + h - 10.0f, glass);
    drawQuad(gx - 3.0f, baseY + 5.0f, gx, baseY + h - 5.0f, frame);
    drawQuad(gx + gw, baseY + 5.0f, gx + gw + 3.0f, baseY + h - 5.0f, frame);
    for (int r = 1; r < floors; ++r) {
      float yy = baseY + (float)r * h / (float)floors;
      drawLine(gx, yy, gx + gw, yy, 1.0f,
               makeColor(0.72f, 0.90f, 0.98f, 0.27f));
    }
  } else if (style % 3 == 1 && !uniformFacade) {
    float gx = (seed % 2 == 0) ? x + w * 0.08f : x + w * 0.62f, gw = w * 0.30f;
    drawQuad(gx, baseY + 8.0f, gx + gw, baseY + h - 9.0f, glass);
    for (int c = 1; c < 3; ++c) {
      float px = gx + (float)c * gw / 3.0f;
      drawLine(px, baseY + 10.0f, px, baseY + h - 11.0f, 1.0f,
               makeColor(0.80f, 0.94f, 1.0f, 0.22f));
    }
  }

  /* floor slabs and accent lines */
  for (int row = 1; row < floors; ++row) {
    float by = baseY + (float)row * h / (float)floors;
    drawQuad(x + 3.0f, by - 1.1f, x + w - 3.0f, by + 1.1f,
             makeColor(0.06f, 0.10f, 0.13f, 0.22f));
    if ((row + seed) % 4 == 0)
      drawQuad(x + 5.0f, by + 1.2f, x + w - 5.0f, by + 3.0f,
               makeColor(accent[seed % 4].r, accent[seed % 4].g,
                         accent[seed % 4].b, 0.34f));
  }

  /* larger, evenly aligned windows */
  float mX = w * 0.10f, mY = h * 0.07f;
  float cW = (w - mX * 2.0f) / (float)cols,
        cH = (h - mY * 2.0f) / (float)floors;
  for (int row = 0; row < floors; ++row) {
    for (int col = 0; col < cols; ++col) {
      /* leave the feature strip visually uninterrupted */
      float center = (float)col + 0.5f;
      if (style % 3 == 0 && center > (float)cols * 0.36f &&
          center < (float)cols * 0.64f)
        continue;
      float wx = x + mX + (float)col * cW + cW * 0.13f,
            wy = baseY + mY + (float)row * cH + cH * 0.17f;
      float ww = cW * 0.72f, wh = cH * 0.60f;
      int pattern = (row * 17 + col * 11 + seed * 7) % 10, lit = pattern < 4;
      drawWindow(wx, wy, ww, wh, night * (lit ? 0.96f : 0.18f), lit);
    }
    if (style == 2 || style == 5) {
      float by = baseY + mY + (float)row * cH + cH * 0.05f;
      if (row % 2 == 1)
        drawBalcony(x + w * 0.06f, by, w * 0.88f, wall);
    }
  }

  /* glass lobby and entrance canopy */
  drawQuad(x + w * 0.28f, baseY, x + w * 0.72f, baseY + 20.0f, glass);
  drawQuad(x + w * 0.22f, baseY + 20.0f, x + w * 0.78f, baseY + 24.0f, frame);
  drawLine(x + w * 0.50f, baseY + 1.0f, x + w * 0.50f, baseY + 19.0f, 1.2f,
           frame);

  drawRooftopDetails(x, baseY + h, w, style, wall);
}

/* ============================================================
   GLASS CURTAIN TOWER
   ============================================================ */

void drawGlassTower(float x, float baseY, float w, float h) {
  float d = getDaylight(), night = 1.0f - d;
  Color glass = blendColor(makeColor(0.025f, 0.08f, 0.16f, 1.0f),
                           makeColor(0.12f, 0.48f, 0.68f, 1.0f), d);
  glass = blendColor(glass, makeColor(0.08f, 0.13f, 0.17f, 1.0f),
                     stormIntensity * 0.60f);
  Color frame = blendColor(makeColor(0.26f, 0.32f, 0.38f, 1.0f),
                           makeColor(0.88f, 0.92f, 0.94f, 1.0f), d);
  Color grid = makeColor(0.70f, 0.88f, 0.98f, d * 0.10f + 0.05f);
  Color cap = blendColor(makeColor(0.16f, 0.42f, 0.58f, 1.0f),
                         makeColor(0.72f, 0.82f, 0.90f, 1.0f), d);

  /* uniform full-glass tower body */
  drawQuad(x + w * 0.12f, baseY, x + w * 0.88f, baseY + h * 0.84f, glass);
  drawQuad(x + w * 0.10f, baseY, x + w * 0.12f, baseY + h * 0.84f, frame);
  drawQuad(x + w * 0.88f, baseY, x + w * 0.90f, baseY + h * 0.84f, frame);
  drawQuad(x + w * 0.12f, baseY + h * 0.82f, x + w * 0.88f, baseY + h * 0.84f,
           frame);

  /* centered window/grid pattern with no extra white front streaks */
  for (int row = 1; row < 14; ++row) {
    float yy = baseY + (float)row * (h * 0.80f) / 14.0f;
    drawLine(x + w * 0.16f, yy, x + w * 0.84f, yy, 1.0f, grid);
  }
  for (int col = 1; col < 5; ++col) {
    float px = x + w * 0.12f + (float)col * (w * 0.76f) / 5.0f;
    drawLine(px, baseY + 8.0f, px, baseY + h * 0.82f, 0.9f,
             makeColor(0.06f, 0.10f, 0.14f, 0.20f));
  }

  /* subtle interior reflections */
  float r1[] = {x + w * 0.28f, baseY + 12.0f,    x + w * 0.34f,
                baseY + 12.0f, x + w * 0.46f,    baseY + h * 0.80f,
                x + w * 0.40f, baseY + h * 0.80f};
  drawPolygon(r1, 4, makeColor(0.78f, 0.94f, 1.0f, d * 0.05f));
  float r2[] = {x + w * 0.58f, baseY + 10.0f,    x + w * 0.64f,
                baseY + 10.0f, x + w * 0.75f,    baseY + h * 0.75f,
                x + w * 0.69f, baseY + h * 0.77f};
  drawPolygon(r2, 4, makeColor(0.74f, 0.92f, 1.0f, d * 0.04f));

  /* night lights */
  for (int row = 0; row < 10; ++row) {
    for (int col = 0; col < 4; ++col) {
      if (((row * 5 + col * 7 + 3) % 5) < 2) {
        float wx = x + w * 0.22f + (float)col * (w * 0.48f) / 3.0f;
        float wy = baseY + 16.0f + (float)row * (h * 0.68f) / 9.0f;
        Color wc = ((row + col) % 3 == 0)
                       ? makeColor(0.68f, 0.88f, 1.0f, night * 0.52f)
                       : makeColor(1.0f, 0.77f, 0.31f, night * 0.58f);
        drawQuad(wx, wy, wx + 10.0f, wy + 6.0f, wc);
      }
    }
  }

  /* lower lobby */
  drawQuad(x + w * 0.24f, baseY, x + w * 0.76f, baseY + 24.0f,
           makeColor(0.12f, 0.34f, 0.48f, 0.94f));
  drawQuad(x + w * 0.20f, baseY + 24.0f, x + w * 0.80f, baseY + 28.0f, frame);

  /* perfect triangular top + small rooftop design */
  float roof[] = {x + w * 0.18f,     baseY + h * 0.84f, x + w * 0.82f,
                  baseY + h * 0.84f, x + w * 0.50f,     baseY + h};
  drawPolygon(roof, 3, glass);
  drawLine(x + w * 0.18f, baseY + h * 0.84f, x + w * 0.50f, baseY + h, 1.6f,
           frame);
  drawLine(x + w * 0.82f, baseY + h * 0.84f, x + w * 0.50f, baseY + h, 1.6f,
           frame);
  drawQuad(x + w * 0.34f, baseY + h + 2.0f, x + w * 0.66f, baseY + h + 7.0f,
           frame);
  drawFilledEllipse(x + w * 0.50f, baseY + h + 12.0f, w * 0.15f, 7.0f, cap, 22);
  drawEllipseOutline(x + w * 0.50f, baseY + h + 12.0f, w * 0.15f, 7.0f, 1.2f,
                     frame, 22);
  drawLine(x + w * 0.50f, baseY + h + 19.0f, x + w * 0.50f, baseY + h + 32.0f,
           1.5f, makeColor(0.14f, 0.17f, 0.20f, 1.0f));
}

/* ============================================================
   CLOCK & WIND TOWER
   ============================================================ */
void drawClockWindTower(float x, float baseY) {
  float d = getDaylight(), night = 1.0f - d;
  Color stone = blendColor(makeColor(0.30f, 0.32f, 0.35f, 1.0f),
                           makeColor(0.90f, 0.84f, 0.70f, 1.0f), d);
  Color stD = multiplyColor(stone, 0.72f);
  Color stL = multiplyColor(stone, 1.12f);
  Color trim = blendColor(makeColor(0.20f, 0.19f, 0.18f, 1.0f),
                          makeColor(0.76f, 0.70f, 0.55f, 1.0f), d);

  /* main tower shaft */
  drawQuad(x - 50.0f, baseY, x + 50.0f, baseY + 212.0f, stone);
  drawQuad(x - 50.0f, baseY, x - 38.0f, baseY + 212.0f, stL);
  drawQuad(x + 38.0f, baseY, x + 50.0f, baseY + 212.0f, stD);
  for (int b = 0; b < 7; ++b) {
    float by = baseY + 24.0f + (float)b * 27.0f;
    drawLine(x - 49.0f, by, x + 49.0f, by, 1.0f,
             makeColor(0.10f, 0.09f, 0.08f, 0.13f));
  }
  drawLine(x - 31.0f, baseY, x - 31.0f, baseY + 212.0f, 1.0f,
           makeColor(0.10f, 0.09f, 0.08f, 0.11f));
  drawLine(x + 31.0f, baseY, x + 31.0f, baseY + 212.0f, 1.0f,
           makeColor(0.10f, 0.09f, 0.08f, 0.11f));

  /* entry arch */
  drawQuad(x - 20.0f, baseY + 10.0f, x + 20.0f, baseY + 52.0f, trim);
  drawFilledEllipse(x, baseY + 52.0f, 20.0f, 10.5f, trim, 30);
  drawFilledEllipse(x, baseY + 52.0f, 14.0f, 6.5f,
                    makeColor(0.10f, 0.13f, 0.17f, 0.96f), 24);
  drawCircleOutline(x, baseY + 52.0f, 20.3f, 1.4f, multiplyColor(trim, 0.72f),
                    28);

  /* windows below clock */
  for (int row = 0; row < 3; ++row) {
    float wy = baseY + 76.0f + (float)row * 27.0f;
    drawWindow(x - 24.0f, wy, 16.0f, 18.0f, night * 0.90f, (row % 2) == 0);
    drawWindow(x + 8.0f, wy, 16.0f, 18.0f, night * 0.90f, (row % 2) != 0);
  }

  /* clock stage */
  float clockY = baseY + 182.0f;
  drawQuad(x - 56.0f, baseY + 208.0f, x + 56.0f, baseY + 229.0f, stL);
  drawFilledCircle(x, clockY, 39.0f, makeColor(0.12f, 0.12f, 0.14f, 1.0f), 60);
  drawFilledCircle(x, clockY, 32.5f,
                   blendColor(makeColor(0.82f, 0.85f, 0.79f, 1.0f),
                              makeColor(0.99f, 0.97f, 0.90f, 1.0f), d),
                   60);
  drawCircleOutline(x, clockY, 32.5f, 2.5f,
                    makeColor(0.18f, 0.16f, 0.12f, 1.0f), 60);
  for (int i = 0; i < 12; ++i) {
    float a = TWO_PI_F * (float)i / 12.0f;
    drawLine(x + fastCos(a) * 22.0f, clockY + fastSin(a) * 22.0f,
             x + fastCos(a) * 28.0f, clockY + fastSin(a) * 28.0f,
             (i % 3 == 0) ? 2.3f : 1.2f, makeColor(0.14f, 0.13f, 0.11f, 1.0f));
  }
  float mA = -globalTime * 0.18f + PI_F * 0.5f,
        hA = -globalTime * 0.035f + PI_F * 0.5f;
  drawLine(x, clockY, x + fastCos(mA) * 23.0f, clockY + fastSin(mA) * 23.0f,
           2.3f, makeColor(0.09f, 0.09f, 0.09f, 1.0f));
  drawLine(x, clockY, x + fastCos(hA) * 14.0f, clockY + fastSin(hA) * 14.0f,
           3.3f, makeColor(0.09f, 0.09f, 0.09f, 1.0f));
  drawFilledCircle(x, clockY, 3.3f, makeColor(0.16f, 0.12f, 0.08f, 1.0f), 16);

  /* upper rectangular chamber */
  drawQuad(x - 40.0f, baseY + 229.0f, x + 40.0f, baseY + 286.0f, stone);
  drawQuad(x - 40.0f, baseY + 229.0f, x - 31.0f, baseY + 286.0f, stL);
  drawQuad(x + 31.0f, baseY + 229.0f, x + 40.0f, baseY + 286.0f, stD);
  drawWindow(x - 16.0f, baseY + 245.0f, 12.0f, 16.0f, night * 0.74f, 1);
  drawWindow(x + 4.0f, baseY + 245.0f, 12.0f, 16.0f, night * 0.74f, 0);
  drawQuad(x - 46.0f, baseY + 286.0f, x + 46.0f, baseY + 294.0f, stL);

  /* top roof */
  drawTriangle(x - 48.0f, baseY + 294.0f, x + 48.0f, baseY + 294.0f, x,
               baseY + 347.0f, stD);
  drawTriangle(x - 34.0f, baseY + 294.0f, x + 34.0f, baseY + 294.0f, x,
               baseY + 337.0f, makeColor(1.0f, 1.0f, 1.0f, d * 0.10f));

  /* turbine hub and 4 smooth blades */
  float rY = baseY + 358.0f;
  drawLine(x, baseY + 347.0f, x, rY, 4.0f,
           makeColor(0.22f, 0.24f, 0.25f, 1.0f));
  drawFilledCircle(x, rY, 11.0f, makeColor(0.28f, 0.30f, 0.32f, 1.0f), 22);
  drawFilledCircle(x, rY, 8.5f, makeColor(0.22f, 0.25f, 0.27f, 1.0f), 22);
  for (int b = 0; b < 4; ++b) {
    float a = towerBladeAngle + (float)b * TWO_PI_F / 4.0f;
    float cx = fastCos(a), sy = fastSin(a);
    float px = -sy, py = cx;
    float bp[] = {x + cx * 7.0f + px * 4.0f,  rY + sy * 7.0f + py * 4.0f,
                  x + cx * 18.0f + px * 9.0f, rY + sy * 18.0f + py * 9.0f,
                  x + cx * 67.0f + px * 7.2f, rY + sy * 67.0f + py * 7.2f,
                  x + cx * 77.0f - px * 2.8f, rY + sy * 77.0f - py * 2.8f,
                  x + cx * 22.0f - px * 3.2f, rY + sy * 22.0f - py * 3.2f};
    drawPolygon(bp, 5, makeColor(0.89f, 0.91f, 0.94f, 0.98f));
    drawLine(x + cx * 8.0f, rY + sy * 8.0f, x + cx * 68.0f, rY + sy * 68.0f,
             1.4f, makeColor(0.30f, 0.33f, 0.35f, 0.78f));
  }
  drawFilledCircle(x, rY, 6.8f, makeColor(0.12f, 0.16f, 0.18f, 1.0f), 18);

  /* base plate */
  drawQuad(x - 58.0f, baseY - 6.0f, x + 58.0f, baseY + 5.0f,
           makeColor(0.17f, 0.18f, 0.18f, 1.0f));
}

/* ============================================================
   CITY SKYLINE
/* ============================================================
   CITY SKYLINE
   ============================================================ */
void drawCitySkyline() {
  drawDistantHills();

  /* varied modern waterfront skyline, built only with OpenGL primitives */
  drawBuilding(-22.0f, 432.0f, 112.0f, 142.0f, 6, 4, 4, 1);
  drawBuilding(92.0f, 432.0f, 105.0f, 188.0f, 8, 4, 0, 2);
  drawBuilding(202.0f, 432.0f, 92.0f, 150.0f, 7, 3, 2, 3);
  drawGlassTower(302.0f, 432.0f, 110.0f, 238.0f);
  drawBuilding(424.0f, 432.0f, 108.0f, 166.0f, 7, 4, 1, 4);
  drawBuilding(538.0f, 432.0f, 100.0f, 198.0f, 8, 4, 3, 5);
  drawBuilding(644.0f, 432.0f, 112.0f, 220.0f, 9, 4, 0, 6);
  drawBuilding(766.0f, 432.0f, 100.0f, 154.0f, 7, 3, 2, 7);

  drawClockWindTower(930.0f, 432.0f);

  drawBuilding(1004.0f, 432.0f, 108.0f, 194.0f, 8, 4, 4, 8);
  drawGlassTower(1120.0f, 432.0f, 116.0f, 250.0f);
  drawBuilding(1248.0f, 432.0f, 106.0f, 172.0f, 7, 4, 5, 9);
  drawGlassTower(1360.0f, 432.0f, 108.0f, 216.0f);
  drawBuilding(1480.0f, 432.0f, 120.0f, 158.0f, 7, 4, 1, 10);

  /* distance haze */
  float d = getDaylight(), haze = (1.0f - d) * 0.04f + stormIntensity * 0.10f;
  drawGradientQuad(0.0f, 430.0f, WORLD_W, 525.0f,
                   makeColor(0.65f, 0.74f, 0.77f, haze),
                   makeColor(0.65f, 0.74f, 0.77f, 0.0f));
}

/* ============================================================
   PALM TREE
   ============================================================ */
void drawPalmLeaf(float x, float y, float length, float angle, float width,
                  Color c) {
  float cx = fastCos(angle), sy = fastSin(angle), px = -sy, py = cx;
  float pts[] = {x,
                 y,
                 x + cx * length * 0.38f + px * width,
                 y + sy * length * 0.38f + py * width,
                 x + cx * length,
                 y + sy * length,
                 x + cx * length * 0.38f - px * width,
                 y + sy * length * 0.38f - py * width};
  drawPolygon(pts, 4, c);
  drawLine(x, y, x + cx * length, y + sy * length, 1.2f,
           multiplyColor(c, 0.55f));
}

void drawPalmTree(float x, float baseY, float scale, float lean, int fg) {
  float d = getDaylight();
  float sway = fastSin(windPhase + x * 0.015f) * (4.0f + windStrength * 10.0f);
  float topX = x + lean + sway;
  float topY = baseY + 118.0f * scale;

  Color trunk = blendColor(makeColor(0.22f, 0.14f, 0.09f, 1.0f),
                           makeColor(0.48f, 0.31f, 0.17f, 1.0f), d);
  trunk = blendColor(trunk, makeColor(0.20f, 0.17f, 0.14f, 1.0f),
                     stormIntensity * 0.45f);
  Color tD = multiplyColor(trunk, 0.62f);

  float pX = x, pY = baseY, pW = 10.0f * scale;
  for (int i = 1; i <= 10; ++i) {
    float t = (float)i / 10.0f;
    float cX = lerpValue(x, topX, t) + fastSin(t * PI_F) * lean * 0.35f;
    float cY = lerpValue(baseY, topY, t);
    float cW = lerpValue(10.0f, 4.5f, t) * scale;
    float qp[] = {pX - pW, pY, pX + pW, pY, cX + cW, cY, cX - cW, cY};
    drawPolygon(qp, 4, trunk);
    drawLine(pX - pW * 0.45f, pY + 2.0f, cX - cW * 0.40f, cY - 2.0f, 1.1f, tD);
    drawLine(cX - cW, cY - 3.0f, cX + cW, cY - 1.0f, 1.0f, tD);
    pX = cX;
    pY = cY;
    pW = cW;
  }

  Color lb = blendColor(makeColor(0.05f, 0.20f, 0.11f, 1.0f),
                        makeColor(0.12f, 0.50f, 0.20f, 1.0f), d);
  Color ly = blendColor(makeColor(0.08f, 0.22f, 0.08f, 1.0f),
                        makeColor(0.32f, 0.56f, 0.14f, 1.0f), d);
  lb = blendColor(lb, makeColor(0.06f, 0.19f, 0.12f, 1.0f),
                  stormIntensity * 0.55f);
  Color lL = multiplyColor(lb, 1.20f);

  for (int i = 0; i < 12; ++i) {
    float bA = (float)i * TWO_PI_F / 12.0f;
    float wB = windStrength * 0.10f * fastSin(windPhase * 1.3f + (float)i);
    float ang = bA + wB;
    float len = (fg ? 74.0f : 60.0f) * scale *
                (0.84f + deterministicNoise(i + (int)x) * 0.26f);
    float vB = 0.28f + fastSin(bA) * 0.18f;
    ang = ang * 0.55f + vB;
    Color lc = (i % 3 == 0) ? ly : ((i % 2 == 0) ? lL : lb);
    drawPalmLeaf(topX, topY, len, ang, 8.0f * scale, lc);
  }
  drawFilledEllipse(topX, topY - 4.0f * scale, 14.0f * scale, 9.5f * scale,
                    multiplyColor(lb, 0.70f), 24);
  /* coconuts */
  drawFilledCircle(topX - 6.0f * scale, topY - 11.0f * scale, 4.5f * scale,
                   makeColor(0.32f, 0.19f, 0.08f, 1.0f), 14);
  drawFilledCircle(topX + 5.0f * scale, topY - 10.0f * scale, 4.2f * scale,
                   makeColor(0.28f, 0.16f, 0.06f, 1.0f), 14);
  drawFilledCircle(topX - 1.0f * scale, topY - 15.0f * scale, 3.8f * scale,
                   makeColor(0.34f, 0.21f, 0.09f, 1.0f), 14);
  drawFilledCircle(topX + 2.0f * scale, topY - 8.0f * scale, 3.5f * scale,
                   makeColor(0.30f, 0.18f, 0.07f, 1.0f), 12);
}

/* ============================================================
   COASTAL TREE (broad-leaf)
   ============================================================ */
void drawCoastalTree(float x, float y, float scale, int seed) {
  float d = getDaylight();
  Color trunk = blendColor(makeColor(0.16f, 0.11f, 0.08f, 1.0f),
                           makeColor(0.44f, 0.29f, 0.17f, 1.0f), d);
  Color l1 = blendColor(makeColor(0.04f, 0.16f, 0.10f, 1.0f),
                        makeColor(0.13f, 0.46f, 0.21f, 1.0f), d);
  Color l2 = multiplyColor(l1, 1.20f);
  Color l3 = blendColor(l1, makeColor(0.28f, 0.50f, 0.10f, 1.0f), 0.3f);
  l1 = blendColor(l1, makeColor(0.06f, 0.15f, 0.10f, 1.0f),
                  stormIntensity * 0.60f);
  l2 = blendColor(l2, makeColor(0.08f, 0.18f, 0.11f, 1.0f),
                  stormIntensity * 0.60f);

  drawQuad(x - 7.0f * scale, y, x + 7.0f * scale, y + 65.0f * scale, trunk);
  drawLine(x - 2.0f * scale, y + 5.0f * scale, x + 1.0f * scale,
           y + 62.0f * scale, 2.0f, multiplyColor(trunk, 0.62f));
  float sway = fastSin(windPhase + (float)seed) * windStrength * 8.0f * scale;
  drawFilledCircle(x - 22.0f * scale + sway, y + 62.0f * scale, 29.0f * scale,
                   l1, 30);
  drawFilledCircle(x + 5.0f * scale + sway, y + 79.0f * scale, 34.0f * scale,
                   l2, 32);
  drawFilledCircle(x + 30.0f * scale + sway, y + 61.0f * scale, 28.0f * scale,
                   l3, 30);
  drawFilledCircle(x + 4.0f * scale + sway, y + 54.0f * scale, 36.0f * scale,
                   l1, 32);
}

/* ============================================================
   STREET LAMP
   ============================================================ */
void drawStreetLamp(float x, float gY, float scale) {
  float d = getDaylight(), night = 1.0f - d;
  Color metal = blendColor(makeColor(0.07f, 0.09f, 0.12f, 1.0f),
                           makeColor(0.20f, 0.24f, 0.26f, 1.0f), d);
  drawQuad(x - 3.0f * scale, gY, x + 3.0f * scale, gY + 84.0f * scale, metal);
  drawQuad(x - 9.0f * scale, gY - 3.0f * scale, x + 9.0f * scale,
           gY + 4.0f * scale, multiplyColor(metal, 0.70f));
  drawLine(x, gY + 82.0f * scale, x + 18.0f * scale, gY + 91.0f * scale,
           4.0f * scale, metal);
  drawFilledEllipse(x + 20.0f * scale, gY + 91.0f * scale, 11.0f * scale,
                    7.0f * scale, metal, 24);
  drawFilledEllipse(x + 20.0f * scale, gY + 88.0f * scale, 7.5f * scale,
                    4.5f * scale,
                    makeColor(1.0f, 0.84f, 0.38f, 0.35f + night * 0.65f), 20);
  if (night > 0.08f) {
    for (int i = 8; i >= 1; --i) {
      float r = (float)i * 14.0f * scale;
      drawFilledCircle(
          x + 20.0f * scale, gY + 82.0f * scale, r,
          makeColor(1.0f, 0.75f, 0.28f, night * 0.008f * (float)(9 - i)), 28);
    }
    float cone[] = {x + 12.0f * scale,  gY + 86.0f * scale, x + 28.0f * scale,
                    gY + 86.0f * scale, x + 65.0f * scale,  gY + 2.0f * scale,
                    x - 20.0f * scale,  gY + 2.0f * scale};
    drawPolygon(cone, 4, makeColor(1.0f, 0.78f, 0.32f, night * 0.08f));
  }
}

void drawBench(float x, float y, float scale) {
  Color wood = makeColor(0.48f, 0.27f, 0.13f, 1.0f),
        dark = multiplyColor(wood, 0.62f);
  drawQuad(x, y + 19.0f * scale, x + 70.0f * scale, y + 27.0f * scale, wood);
  drawQuad(x, y + 34.0f * scale, x + 70.0f * scale, y + 42.0f * scale, wood);
  drawLine(x + 6.0f * scale, y + 20.0f * scale, x + 6.0f * scale,
           y + 43.0f * scale, 3.0f * scale, dark);
  drawLine(x + 64.0f * scale, y + 20.0f * scale, x + 64.0f * scale,
           y + 43.0f * scale, 3.0f * scale, dark);
  drawLine(x + 13.0f * scale, y, x + 13.0f * scale, y + 22.0f * scale,
           4.0f * scale, makeColor(0.13f, 0.16f, 0.17f, 1.0f));
  drawLine(x + 57.0f * scale, y, x + 57.0f * scale, y + 22.0f * scale,
           4.0f * scale, makeColor(0.13f, 0.16f, 0.17f, 1.0f));
}

void drawHotAirBalloon(float x, float y, float scale, float drift, Color bodyA,
                       Color bodyB) {
  (void)bodyA;
  (void)bodyB;
  glPushMatrix();
  glTranslatef(x + drift, y, 0.0f);
  glScalef(scale, scale, 1.0f);

  /* rainbow balloon with a gentle rounded envelope */
  drawFilledEllipse(0.0f, 0.0f, 30.0f, 39.0f,
                    makeColor(0.96f, 0.96f, 0.96f, 0.94f), 34);
  drawQuad(-26.0f, -24.0f, -18.0f, 24.0f,
           makeColor(0.92f, 0.16f, 0.20f, 0.95f));
  drawQuad(-18.0f, -28.0f, -10.0f, 28.0f,
           makeColor(0.97f, 0.54f, 0.16f, 0.95f));
  drawQuad(-10.0f, -31.0f, -2.0f, 31.0f, makeColor(0.98f, 0.84f, 0.18f, 0.95f));
  drawQuad(-2.0f, -33.0f, 6.0f, 33.0f, makeColor(0.16f, 0.72f, 0.30f, 0.95f));
  drawQuad(6.0f, -30.0f, 14.0f, 30.0f, makeColor(0.18f, 0.56f, 0.92f, 0.95f));
  drawQuad(14.0f, -25.0f, 22.0f, 25.0f, makeColor(0.58f, 0.34f, 0.90f, 0.95f));
  drawFilledEllipse(0.0f, 8.0f, 20.0f, 20.0f,
                    makeColor(1.0f, 1.0f, 1.0f, 0.17f), 24);
  drawEllipseOutline(0.0f, 0.0f, 30.0f, 39.0f, 1.2f,
                     makeColor(0.82f, 0.86f, 0.92f, 0.58f), 34);

  drawLine(-11.0f, -26.0f, -7.0f, -46.0f, 1.4f,
           makeColor(0.34f, 0.22f, 0.10f, 1.0f));
  drawLine(11.0f, -26.0f, 7.0f, -46.0f, 1.4f,
           makeColor(0.34f, 0.22f, 0.10f, 1.0f));
  drawLine(-5.0f, -26.0f, -3.0f, -46.0f, 1.2f,
           makeColor(0.34f, 0.22f, 0.10f, 1.0f));
  drawLine(5.0f, -26.0f, 3.0f, -46.0f, 1.2f,
           makeColor(0.34f, 0.22f, 0.10f, 1.0f));
  drawQuad(-8.0f, -54.0f, 8.0f, -44.0f, makeColor(0.54f, 0.34f, 0.14f, 1.0f));
  drawQuad(-5.0f, -44.0f, 5.0f, -40.0f, makeColor(0.13f, 0.13f, 0.13f, 1.0f));

  /* visible burner flame */
  drawTriangle(-2.8f, -44.0f, 0.0f, -32.0f, 2.8f, -44.0f,
               makeColor(1.0f, 0.72f, 0.14f, 0.95f));
  drawTriangle(-1.4f, -44.0f, 0.0f, -37.0f, 1.4f, -44.0f,
               makeColor(1.0f, 0.95f, 0.62f, 0.96f));
  drawFilledEllipse(0.0f, -39.0f, 4.8f, 5.8f,
                    makeColor(1.0f, 0.62f, 0.10f, 0.16f), 18);
  glPopMatrix();
}

void drawTrafficLightPole(float x, float baseY, float scale, int facingLeft) {
  Color pole = makeColor(0.18f, 0.19f, 0.20f, 1.0f);
  Color poleHi = makeColor(0.33f, 0.35f, 0.36f, 0.65f);
  Color housing = makeColor(0.06f, 0.07f, 0.09f, 0.99f);
  float s = scale;
  float armDir = facingLeft ? -1.0f : 1.0f;
  float headX = x + 25.0f * armDir * s;

  drawQuad(x - 4.0f * s, baseY, x + 4.0f * s, baseY + 88.0f * s, pole);
  drawQuad(x - 2.2f * s, baseY, x - 0.4f * s, baseY + 88.0f * s, poleHi);
  drawRoundedPanel(x - 10.0f * s, baseY - 3.0f * s, 20.0f * s, 8.0f * s,
                   2.5f * s, makeColor(0.10f, 0.11f, 0.12f, 1.0f));
  drawQuad(x, baseY + 77.0f * s, headX, baseY + 82.0f * s, pole);
  drawQuad(x, baseY + 79.0f * s, headX, baseY + 80.7f * s, poleHi);
  drawRoundedPanel(headX - 12.0f * s, baseY + 47.0f * s, 24.0f * s, 40.0f * s,
                   4.4f * s, housing);
  drawQuad(headX - 8.5f * s, baseY + 48.5f * s, headX + 8.5f * s,
           baseY + 84.5f * s, makeColor(0.12f, 0.13f, 0.14f, 1.0f));

  Color off = makeColor(0.17f, 0.17f, 0.17f, 0.95f);
  Color redC =
      trafficSignalState == 2 ? makeColor(0.98f, 0.16f, 0.16f, 1.0f) : off;
  Color yellowC =
      trafficSignalState == 1 ? makeColor(0.98f, 0.84f, 0.14f, 1.0f) : off;
  Color greenC =
      trafficSignalState == 0 ? makeColor(0.16f, 0.86f, 0.30f, 1.0f) : off;
  float cx = headX;
  float ys[3] = {79.0f * s, 68.0f * s, 57.0f * s};
  Color cols[3] = {redC, yellowC, greenC};
  for (int i = 0; i < 3; ++i) {
    drawQuad(cx - 7.0f * s, baseY + ys[i] + 1.5f * s, cx + 7.0f * s,
             baseY + ys[i] + 4.5f * s, makeColor(0.03f, 0.03f, 0.03f, 0.92f));
    drawFilledCircle(cx, baseY + ys[i], 4.5f * s, cols[i], 18);
    drawFilledCircle(cx - 1.1f * s, baseY + ys[i] + 1.1f * s, 1.4f * s,
                     makeColor(1.0f, 1.0f, 1.0f, 0.35f), 10);
    if ((i == 0 && trafficSignalState == 2) ||
        (i == 1 && trafficSignalState == 1) ||
        (i == 2 && trafficSignalState == 0))
      drawFilledCircle(cx, baseY + ys[i], 8.5f * s,
                       makeColor(cols[i].r, cols[i].g, cols[i].b, 0.12f), 18);
  }
}

/* ============================================================
   ROAD + PROMENADE
   ============================================================ */
void drawPromenadeAndRoad() {
  float d = getDaylight(), wet = maximumValue(rainIntensity, surgeLevel * 0.7f);
  Color roadDry = blendColor(makeColor(0.09f, 0.10f, 0.13f, 1.0f),
                             makeColor(0.24f, 0.26f, 0.28f, 1.0f), d);
  Color road =
      blendColor(roadDry, makeColor(0.06f, 0.09f, 0.12f, 1.0f), wet * 0.75f);

  /* road surface */
  drawQuad(0.0f, 355.0f, WORLD_W, 434.0f, road);
  drawQuad(0.0f, 428.0f, WORLD_W, 441.0f, makeColor(0.18f, 0.20f, 0.20f, 1.0f));
  drawQuad(0.0f, 346.0f, WORLD_W, 358.0f, makeColor(0.11f, 0.12f, 0.13f, 1.0f));

  /* asphalt texture */
  for (int i = 0; i < 80; ++i) {
    float tx = deterministicNoise(i * 3 + 900) * WORLD_W,
          ty = 358.0f + deterministicNoise(i * 3 + 901) * 70.0f;
    drawFilledCircle(tx, ty, 1.8f + deterministicNoise(i * 3 + 902) * 2.5f,
                     makeColor(0.04f, 0.05f, 0.06f, 0.14f), 8);
  }
  /* lane markings */
  for (int i = 0; i < 16; ++i) {
    float lx = (float)i * 115.0f - 20.0f;
    /* skip the intersection area to remove the dots */
    if (lx > 700.0f && lx < 860.0f)
      continue;
    drawQuad(lx, 392.0f, lx + 57.0f, 397.0f,
             makeColor(0.93f, 0.87f, 0.58f, 0.94f));
  }
  drawLine(0.0f, 365.0f, WORLD_W, 365.0f, 2.2f,
           makeColor(0.88f, 0.89f, 0.86f, 0.70f));
  drawLine(0.0f, 425.0f, WORLD_W, 425.0f, 2.2f,
           makeColor(0.88f, 0.89f, 0.86f, 0.70f));

  /* zebra crossing in the middle (horizontal stripes, narrower width) */
  for (float zy = 368.0f; zy <= 422.0f; zy += 7.0f) {
    drawQuad(780.0f, zy, 815.0f, zy + 3.5f, makeColor(0.9f, 0.9f, 0.9f, 0.85f));
  }

  /* wet road reflections */
  if (wet > 0.08f) {
    for (int i = 0; i < 20; ++i) {
      float rx = deterministicNoise(i * 4 + 2) * WORLD_W,
            ry = 363.0f + deterministicNoise(i * 4 + 3) * 57.0f;
      float rw = 25.0f + deterministicNoise(i * 4 + 4) * 90.0f;
      drawFilledEllipse(rx, ry, rw, 4.0f + wet * 4.0f,
                        makeColor(0.30f, 0.48f, 0.58f, wet * 0.10f), 24);
    }
  }

  /* promenade pavement */
  Color pavement = blendColor(makeColor(0.24f, 0.25f, 0.26f, 1.0f),
                              makeColor(0.66f, 0.63f, 0.56f, 1.0f), d);
  pavement =
      blendColor(pavement, makeColor(0.27f, 0.30f, 0.30f, 1.0f), wet * 0.55f);
  drawQuad(0.0f, 311.0f, WORLD_W, 347.0f, pavement);
  for (int i = 0; i < 32; ++i) {
    float px = (float)i * 52.0f;
    drawLine(px, 311.0f, px + 12.0f, 347.0f, 1.0f,
             makeColor(0.15f, 0.16f, 0.16f, 0.20f));
  }

  /* kerb + railing */
  drawQuad(0.0f, 304.0f, WORLD_W, 314.0f, makeColor(0.33f, 0.34f, 0.32f, 1.0f));
  drawQuad(0.0f, 294.0f, WORLD_W, 305.0f, makeColor(0.17f, 0.18f, 0.17f, 1.0f));
  for (int i = 0; i < 33; ++i) {
    float rx = (float)i * 50.0f;
    drawLine(rx, 304.0f, rx, 341.0f, 2.0f,
             makeColor(0.12f, 0.15f, 0.16f, 1.0f));
    drawLine(rx, 334.0f, rx + 50.0f, 334.0f, 3.0f,
             makeColor(0.12f, 0.15f, 0.16f, 1.0f));
    drawLine(rx, 320.0f, rx + 50.0f, 320.0f, 1.5f,
             makeColor(0.12f, 0.15f, 0.16f, 0.70f));
  }

  /* traffic signal system with stop lines */
  drawQuad(742.0f, 366.0f, 746.0f, 389.0f,
           makeColor(0.95f, 0.95f, 0.92f, 0.86f));
  drawQuad(854.0f, 401.0f, 858.0f, 424.0f,
           makeColor(0.95f, 0.95f, 0.92f, 0.86f));

  drawCoastalTree(145.0f, 434.0f, 0.56f, 1);
  drawCoastalTree(520.0f, 434.0f, 0.55f, 2);
  drawCoastalTree(1110.0f, 434.0f, 0.56f, 3);
  drawCoastalTree(1450.0f, 434.0f, 0.54f, 4);
}

void drawPromenadeForegroundObjects() {
  /* street lamps and benches moved here so they draw in front of vehicles */
  for (int i = 0; i < 8; ++i)
    drawStreetLamp(75.0f + (float)i * 215.0f, 343.0f, 0.72f);

  drawBench(235.0f, 309.0f, 0.72f);
  drawBench(720.0f, 309.0f, 0.72f);
  drawBench(1275.0f, 309.0f, 0.72f);
}

void drawForegroundRoadPalms() {
  drawPalmTree(34.0f, 270.0f, 0.92f, 10.0f, 1);
  drawPalmTree(1544.0f, 270.0f, 0.96f, -10.0f, 1);
}

void drawTrafficSignalForeground() {
  drawTrafficLightPole(734.0f, 347.0f, 0.90f, 0);
  drawTrafficLightPole(866.0f, 347.0f, 0.90f, 1);
}

/* ============================================================
   WHEEL + VEHICLES
   ============================================================ */
void drawWheel(float x, float y, float radius, float rotationAngle) {
  drawFilledCircle(x, y, radius, makeColor(0.040f, 0.046f, 0.052f, 1.0f), 32);
  drawFilledCircle(x, y, radius * 0.56f, makeColor(0.46f, 0.49f, 0.50f, 1.0f),
                   28);
  drawFilledCircle(x, y, radius * 0.22f, makeColor(0.12f, 0.14f, 0.15f, 1.0f),
                   20);
  for (int i = 0; i < 6; ++i) {
    float a = rotationAngle + (float)i * TWO_PI_F / 6.0f;
    drawLine(x + fastCos(a) * radius * 0.25f, y + fastSin(a) * radius * 0.25f,
             x + fastCos(a) * radius * 0.52f, y + fastSin(a) * radius * 0.52f,
             1.0f, makeColor(0.14f, 0.16f, 0.17f, 1.0f));
  }
}

void drawCar(float x, float y, float scale, Color body, int dir, int type,
             float wheelRot) {

  float night = getNightAmount();
  Color glass = makeColor(0.58f, 0.84f, 0.96f, 0.93f);
  Color glassDark = makeColor(0.18f, 0.42f, 0.60f, 0.97f);
  Color trimDark = makeColor(0.08f, 0.09f, 0.11f, 1.0f);
  Color headLight = makeColor(1.0f, 0.94f, 0.74f, 1.0f);
  Color tailLight = makeColor(0.92f, 0.14f, 0.12f, 1.0f);
  Color bodyHi = makeColor(minimumValue(body.r * 1.32f + 0.08f, 1.0f),
                           minimumValue(body.g * 1.32f + 0.08f, 1.0f),
                           minimumValue(body.b * 1.32f + 0.08f, 1.0f), 1.0f);
  Color bodyShd = multiplyColor(body, 0.55f);
  Color chrome = makeColor(0.82f, 0.85f, 0.88f, 1.0f);
  Color glassGlare = makeColor(0.92f, 0.97f, 1.0f, 0.50f);

  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef((float)dir * scale, scale, 1.0f);

  if (type == 0) { /* realistic modern sedan */
    /* underbody dark */
    float under[] = {-50.0f, 1.0f, 50.0f, 1.0f, 46.0f, 5.0f, -46.0f, 5.0f};
    drawPolygon(under, 4, trimDark);
    /* main body */
    drawQuad(-50.0f, 5.0f, 48.0f, 22.0f, body);
    /* roof */
    float roofPts[] = {-25.0f, 22.0f, -15.0f, 36.0f,
                       15.0f,  36.0f, 25.0f,  22.0f};
    drawPolygon(roofPts, 4, body);
    /* windows */
    float rearWin[] = {-23.0f, 23.0f, -14.0f, 34.5f,
                       -2.0f,  34.5f, -2.0f,  23.0f};
    float frontWin[] = {2.0f, 23.0f, 2.0f, 34.5f, 14.0f, 34.5f, 23.0f, 23.0f};
    drawPolygon(rearWin, 4, glass);
    drawPolygon(frontWin, 4, glass);
    /* B-pillar */
    drawQuad(-2.0f, 23.0f, 2.0f, 36.0f, trimDark);
    /* chrome grille & bumper */
    drawQuad(40.0f, 6.5f, 50.0f, 11.0f, chrome);
    drawLine(40.0f, 14.5f, 50.0f, 14.5f, 1.4f, chrome);
    /* headlights */
    drawFilledEllipse(47.0f, 14.5f, 4.5f, 3.5f, headLight, 16);
    drawFilledEllipse(47.0f, 8.5f, 3.5f, 2.8f,
                      makeColor(0.70f, 0.85f, 1.0f, 0.90f), 14);
    /* tail lights */
    drawFilledEllipse(-45.0f, 14.5f, 4.0f, 3.2f, tailLight, 16);
    drawLine(-42.0f, 18.0f, -42.0f, 12.0f, 2.0f, tailLight);
    if (night > 0.05f || stormIntensity > 0.35f) {
      float bm[] = {48.0f, 6.0f, 48.0f, 20.0f, 118.0f, 18.0f, 118.0f, 0.0f};
      drawPolygon(bm, 4,
                  makeColor(1.0f, 0.93f, 0.70f,
                            night * 0.12f + stormIntensity * 0.08f));
    }
    drawWheel(-28.0f, 4.0f, 10.8f, wheelRot);
    drawWheel(27.0f, 4.0f, 10.8f, wheelRot);

  } else if (type == 1) { /* modern city bus */
    /* underbody */
    drawQuad(-62.0f, 1.5f, 62.0f, 5.5f, trimDark);
    drawRoundedPanel(-60.0f, 5.0f, 120.0f, 42.0f, 8.0f, body);
    /* destination board strip */
    drawQuad(-56.0f, 35.0f, 36.0f, 42.0f, trimDark);
    drawQuad(-54.0f, 36.5f, 34.0f, 40.5f,
             makeColor(0.20f, 0.56f, 0.96f, 0.90f));
    /* windows */
    drawQuad(-52.0f, 15.0f, 35.0f, 30.0f, glassDark);
    for (int i = 0; i < 4; ++i) {
      drawQuad(-50.0f + (float)i * 19.0f, 16.5f, -36.0f + (float)i * 19.0f,
               28.5f, glass);
    }
    drawQuad(39.0f, 16.5f, 57.0f, 30.0f, glass); /* front windshield */
    /* driver door */
    drawQuad(20.0f, 13.0f, 37.0f, 37.0f, makeColor(0.84f, 0.91f, 0.96f, 1.0f));
    /* mid horizontal chrome strip */
    drawLine(-52.0f, 21.5f, 57.0f, 21.5f, 1.6f, chrome);
    /* lights */
    drawFilledEllipse(58.0f, 15.5f, 4.8f, 3.8f, headLight, 16);
    drawFilledEllipse(58.0f, 9.5f, 3.4f, 2.8f,
                      makeColor(0.60f, 0.80f, 1.0f, 0.85f), 14);
    drawFilledEllipse(-56.0f, 15.0f, 4.0f, 3.2f, tailLight, 16);
    drawLine(-55.0f, 20.0f, -55.0f, 12.0f, 2.2f, tailLight);
    drawWheel(-36.0f, 4.5f, 12.0f, wheelRot);
    drawWheel(36.0f, 4.5f, 12.0f, wheelRot);

  } else if (type == 2) { /* realistic modern SUV */
    float under2[] = {-50.0f, 1.5f, 48.0f, 1.5f, 46.0f, 5.5f, -48.0f, 5.5f};
    drawPolygon(under2, 4, trimDark);
    /* main body */
    drawQuad(-48.0f, 5.5f, 46.0f, 25.0f, body);
    /* roof */
    float roofPts[] = {-45.0f, 25.0f, -40.0f, 40.0f,
                       15.0f,  40.0f, 25.0f,  25.0f};
    drawPolygon(roofPts, 4, body);
    /* window band */
    float winBand[] = {-43.0f, 26.5f, -39.0f, 38.0f,
                       14.0f,  38.0f, 23.0f,  26.5f};
    drawPolygon(winBand, 4, glassDark);
    /* pillar */
    drawQuad(-10.0f, 26.5f, -6.0f, 38.0f, trimDark);
    drawQuad(6.0f, 26.5f, 9.0f, 38.0f, trimDark);
    /* chrome grille */
    drawQuad(38.0f, 7.0f, 47.0f, 13.0f, chrome);
    drawLine(38.0f, 16.5f, 47.0f, 16.5f, 1.3f, chrome);
    /* lights */
    drawFilledEllipse(44.5f, 14.5f, 5.0f, 4.0f, headLight, 16);
    drawFilledEllipse(44.5f, 8.5f, 3.8f, 3.0f,
                      makeColor(0.60f, 0.82f, 1.0f, 0.88f), 14);
    drawFilledEllipse(-45.5f, 14.5f, 4.2f, 3.4f, tailLight, 16);
    drawLine(-45.0f, 19.0f, -45.0f, 11.5f, 2.2f, tailLight);
    drawWheel(-28.0f, 4.5f, 11.8f, wheelRot);
    drawWheel(27.0f, 4.5f, 11.8f, wheelRot);

  } else if (type == 4) { /* modern hatchback */
    float under4[] = {-48.0f, 1.5f, 44.0f, 1.5f, 42.0f, 5.5f, -46.0f, 5.5f};
    drawPolygon(under4, 4, trimDark);
    drawQuad(-46.0f, 5.5f, 42.0f, 22.0f, body);
    /* roof */
    float roofPts[] = {-45.0f, 22.0f, -35.0f, 36.0f, 8.0f, 36.0f, 20.0f, 22.0f};
    drawPolygon(roofPts, 4, body);
    /* windows */
    float w1[] = {-42.0f, 23.5f, -34.0f, 34.0f, -2.0f, 34.0f, -2.0f, 23.5f};
    float w2[] = {2.0f, 23.5f, 2.0f, 34.0f, 7.0f, 34.0f, 18.0f, 23.5f};
    drawPolygon(w1, 4, glass);
    drawPolygon(w2, 4, glass);
    drawQuad(-2.0f, 23.5f, 2.0f, 36.0f, trimDark);
    /* chrome front */
    drawQuad(33.0f, 7.0f, 42.0f, 12.0f, chrome);
    drawFilledEllipse(40.0f, 15.0f, 4.5f, 3.6f, headLight, 16);
    drawFilledEllipse(-43.0f, 14.5f, 3.8f, 3.0f, tailLight, 16);
    drawLine(-43.0f, 18.5f, -43.0f, 11.0f, 2.0f, tailLight);
    drawWheel(-24.0f, 4.5f, 10.8f, wheelRot);
    drawWheel(22.0f, 4.5f, 10.8f, wheelRot);

  } else if (type == 5) { /* modern luxury coach bus */
    drawQuad(-72.0f, 1.5f, 72.0f, 5.0f, trimDark);
    drawRoundedPanel(-70.0f, 5.0f, 140.0f, 42.0f, 9.0f, body);
    /* dark destination banner */
    drawQuad(-64.0f, 37.5f, 46.0f, 43.5f, trimDark);
    drawQuad(-62.0f, 38.5f, 44.0f, 42.5f,
             makeColor(0.10f, 0.42f, 0.88f, 0.90f));
    /* wide window band */
    drawQuad(-62.0f, 16.0f, 40.0f, 32.5f, glassDark);
    for (int i = 0; i < 5; ++i) {
      drawQuad(-60.0f + (float)i * 19.5f, 17.5f, -45.5f + (float)i * 19.5f,
               31.0f, glass);
    }
    drawQuad(44.0f, 16.0f, 65.0f, 33.5f, glass); /* front windshield */
    drawLine(-64.0f, 22.0f, 65.0f, 22.0f, 1.6f, chrome);
    drawFilledEllipse(68.0f, 15.0f, 5.0f, 4.0f, headLight, 16);
    drawFilledEllipse(68.0f, 9.0f, 3.6f, 2.9f,
                      makeColor(0.60f, 0.82f, 1.0f, 0.85f), 14);
    drawFilledEllipse(-67.0f, 15.0f, 4.2f, 3.3f, tailLight, 16);
    drawLine(-67.0f, 20.5f, -67.0f, 11.5f, 2.4f, tailLight);
    drawWheel(-42.0f, 4.5f, 11.8f, wheelRot);
    drawWheel(42.0f, 4.5f, 11.8f, wheelRot);

  } else if (type == 3) { /* modern pickup / minivan — type==3 */
    float under3[] = {-54.0f, 1.5f, 51.0f, 1.5f, 49.0f, 5.5f, -52.0f, 5.5f};
    drawPolygon(under3, 4, trimDark);
    /* pickup cabin */
    drawQuad(-10.0f, 5.5f, 48.0f, 24.0f, body);
    /* pickup bed */
    drawQuad(-52.0f, 5.5f, -10.0f, 18.0f, body);
    /* roof */
    float roofPts[] = {-10.0f, 24.0f, -5.0f, 38.0f, 15.0f, 38.0f, 25.0f, 24.0f};
    drawPolygon(roofPts, 4, body);
    /* windows */
    float w1[] = {-8.0f, 25.5f, -4.0f, 36.0f, 2.0f, 36.0f, 2.0f, 25.5f};
    float w2[] = {6.0f, 25.5f, 6.0f, 36.0f, 14.0f, 36.0f, 23.0f, 25.5f};
    drawPolygon(w1, 4, glass);
    drawPolygon(w2, 4, glass);
    drawQuad(2.0f, 25.5f, 6.0f, 38.0f, trimDark);
    /* cargo bed liner */
    drawQuad(-50.0f, 18.0f, -10.0f, 20.0f, trimDark);
    drawQuad(38.0f, 8.0f, 49.0f, 14.0f, chrome);
    drawFilledEllipse(47.5f, 15.0f, 4.8f, 3.8f, headLight, 16);
    drawFilledEllipse(47.5f, 8.5f, 3.5f, 2.8f,
                      makeColor(0.60f, 0.82f, 1.0f, 0.85f), 14);
    drawFilledEllipse(-49.5f, 14.0f, 4.0f, 3.2f, tailLight, 16);
    drawLine(-49.5f, 19.0f, -49.5f, 11.0f, 2.2f, tailLight);
    drawWheel(-30.0f, 4.5f, 10.8f, wheelRot);
    drawWheel(27.0f, 4.5f, 10.8f, wheelRot);
  } else if (type == 6) { /* Police SUV */
    /* SUV body but police colors */
    drawQuad(-48.0f, 5.5f, 46.0f, 25.0f,
             makeColor(0.12f, 0.12f, 0.14f, 1.0f)); // black body
    drawQuad(-18.0f, 10.0f, 20.0f, 25.0f,
             makeColor(0.95f, 0.95f, 0.95f, 1.0f)); // white doors
    /* roof */
    float roofPts[] = {-45.0f, 25.0f, -40.0f, 40.0f,
                       15.0f,  40.0f, 25.0f,  25.0f};
    drawPolygon(roofPts, 4, makeColor(0.95f, 0.95f, 0.95f, 1.0f));
    /* siren */
    drawQuad(-18.0f, 40.0f, -6.0f, 43.5f, makeColor(0.9f, 0.15f, 0.15f, 1.0f));
    drawQuad(-6.0f, 40.0f, 6.0f, 43.5f, makeColor(0.8f, 0.8f, 0.8f, 1.0f));
    drawQuad(6.0f, 40.0f, 18.0f, 43.5f, makeColor(0.15f, 0.4f, 0.9f, 1.0f));
    /* windows */
    float winBand[] = {-43.0f, 26.5f, -39.0f, 38.0f,
                       14.0f,  38.0f, 23.0f,  26.5f};
    drawPolygon(winBand, 4, glassDark);
    drawQuad(-10.0f, 26.5f, -6.0f, 38.0f, trimDark);
    drawQuad(6.0f, 26.5f, 9.0f, 38.0f, trimDark);
    /* lights & bumper */
    drawQuad(38.0f, 7.0f, 47.0f, 13.0f, chrome);
    drawFilledEllipse(44.5f, 14.5f, 5.0f, 4.0f, headLight, 16);
    drawFilledEllipse(-45.5f, 14.5f, 4.2f, 3.4f, tailLight, 16);
    drawWheel(-28.0f, 4.5f, 11.8f, wheelRot);
    drawWheel(27.0f, 4.5f, 11.8f, wheelRot);
  } else if (type == 7) { /* Ambulance */
    /* van body */
    float vanPts[] = {-55.0f, 5.0f,  44.0f, 5.0f,   44.0f,
                      24.0f,  34.0f, 38.0f, -55.0f, 38.0f};
    drawPolygon(vanPts, 5, makeColor(0.96f, 0.96f, 0.96f, 1.0f));
    /* red stripe */
    drawQuad(-55.0f, 18.0f, 44.0f, 21.0f, makeColor(0.88f, 0.15f, 0.15f, 1.0f));
    /* red cross */
    drawQuad(-18.0f, 24.0f, -8.0f, 32.0f, makeColor(0.88f, 0.15f, 0.15f, 1.0f));
    drawQuad(-15.0f, 21.0f, -11.0f, 35.0f,
             makeColor(0.88f, 0.15f, 0.15f, 1.0f));
    /* side window */
    drawQuad(23.0f, 24.0f, 33.0f, 35.0f, glassDark);
    /* windshield */
    drawTriangle(34.0f, 35.0f, 44.0f, 24.0f, 34.0f, 24.0f, glassDark);
    /* siren */
    drawQuad(-40.0f, 38.0f, -30.0f, 41.5f, makeColor(0.9f, 0.15f, 0.15f, 1.0f));
    drawQuad(18.0f, 38.0f, 28.0f, 41.5f, makeColor(0.15f, 0.4f, 0.9f, 1.0f));
    /* lights & bumper */
    drawQuad(40.0f, 5.0f, 46.0f, 10.0f, trimDark);
    drawQuad(-55.0f, 5.0f, -49.0f, 10.0f, trimDark);
    drawFilledEllipse(43.0f, 14.0f, 4.0f, 3.5f, headLight, 16);
    drawFilledEllipse(-54.0f, 14.0f, 3.5f, 3.5f, tailLight, 16);
    drawWheel(-35.0f, 4.0f, 11.5f, wheelRot);
    drawWheel(25.0f, 4.0f, 11.5f, wheelRot);
  }
  glPopMatrix();
}

void drawVehicles() {
  /* Upper lane (further away, behind) */
  for (int i = 0; i < ACTIVE_VEHICLES; ++i) {
    if (vehicles[i].y > 390.0f) {
      Color body = makeColor(vehicles[i].bodyR, vehicles[i].bodyG,
                             vehicles[i].bodyB, 1.0f);
      float x = vehicles[i].x + manualVehicleShift;
      float bob = 0.0f;
      if (absoluteValue(vehicleActualMove[i]) > 0.01f)
        bob = fastSin(globalTime * 3.0f + (float)i) * 0.35f;
      drawCar(x, vehicles[i].y + bob, vehicles[i].scale, body,
              vehicles[i].direction, vehicles[i].type, vehicleWheelRot[i]);
    }
  }
  /* Lower lane (closer, in front) */
  for (int i = 0; i < ACTIVE_VEHICLES; ++i) {
    if (vehicles[i].y <= 390.0f) {
      Color body = makeColor(vehicles[i].bodyR, vehicles[i].bodyG,
                             vehicles[i].bodyB, 1.0f);
      float x = vehicles[i].x + manualVehicleShift;
      float bob = 0.0f;
      if (absoluteValue(vehicleActualMove[i]) > 0.01f)
        bob = fastSin(globalTime * 3.0f + (float)i) * 0.35f;
      drawCar(x, vehicles[i].y + bob, vehicles[i].scale, body,
              vehicles[i].direction, vehicles[i].type, vehicleWheelRot[i]);
    }
  }
}

/* ============================================================
   BEACH
   ============================================================ */
void drawBeachGradient() {
  float d = getDaylight();
  Color dryD = makeColor(0.25f, 0.23f, 0.20f, 1.0f),
        dryDay = makeColor(0.90f, 0.76f, 0.50f, 1.0f);
  Color wetD = makeColor(0.16f, 0.18f, 0.18f, 1.0f),
        wetDay = makeColor(0.58f, 0.52f, 0.39f, 1.0f);
  Color drySand = blendColor(dryD, dryDay, d),
        wetSand = blendColor(wetD, wetDay, d);
  drySand = blendColor(drySand, makeColor(0.28f, 0.27f, 0.24f, 1.0f),
                       stormIntensity * 0.60f);
  wetSand = blendColor(wetSand, makeColor(0.20f, 0.23f, 0.23f, 1.0f),
                       stormIntensity * 0.60f);

  const int ss = 16;
  for (int i = 0; i < ss; ++i) {
    float t1 = (float)i / (float)ss, t2 = (float)(i + 1) / (float)ss;
    float y1 = 205.0f + t1 * 90.0f, y2 = 205.0f + t2 * 90.0f;
    drawGradientQuad(0.0f, y1, WORLD_W, y2, blendColor(wetSand, drySand, t1),
                     blendColor(wetSand, drySand, t2));
  }
  /* sand grain texture */
  for (int i = 0; i < 400; ++i) {
    float gx = deterministicNoise(i * 5 + 1) * WORLD_W,
          gy = 215.0f + deterministicNoise(i * 5 + 2) * 77.0f;
    float sz = 0.6f + deterministicNoise(i * 5 + 3) * 1.5f,
          sh = 0.68f + deterministicNoise(i * 5 + 4) * 0.28f;
    Color gr = multiplyColor(drySand, sh);
    gr.a = 0.38f;
    drawFilledCircle(gx, gy, sz, gr, 8);
  }
  /* tide marks */
  for (int i = 0; i < 12; ++i) {
    float ry = 215.0f + (float)i * 5.0f,
          wig = fastSin((float)i * 1.2f + wavePhase * 0.3f) * 18.0f;
    drawLine(40.0f + wig, ry, WORLD_W - 40.0f + wig * 0.5f, ry, 0.8f,
             makeColor(0.42f, 0.38f, 0.28f, 0.20f));
  }
}

void drawFootprints(float x, float y, int count, float spacing, int dir) {
  Color print = makeColor(0.24f, 0.19f, 0.12f, 0.34f);
  for (int i = 0; i < count; ++i) {
    float px = x + (float)dir * (float)i * spacing,
          py = y + fastSin((float)i * 0.8f) * 7.0f;
    float side = (i % 2 == 0) ? -4.0f : 4.0f;
    drawFilledEllipse(px, py + side, 4.2f, 7.0f, print, 16);
    drawFilledCircle(px + 1.0f * (float)dir, py + side + 6.0f, 1.7f, print, 10);
  }
}

void drawBeachUmbrella(float x, float y, float scale, Color canopy) {
  drawLine(x, y, x, y + 84.0f * scale, 4.0f * scale,
           makeColor(0.48f, 0.33f, 0.20f, 1.0f));
  drawLine(x, y + 84.0f * scale, x + 17.0f * scale, y + 50.0f * scale,
           2.0f * scale, makeColor(0.48f, 0.33f, 0.20f, 0.85f));
  float cp[] = {x - 62.0f * scale,
                y + 78.0f * scale,
                x - 49.0f * scale,
                y + 98.0f * scale,
                x - 25.0f * scale,
                y + 111.0f * scale,
                x,
                y + 116.0f * scale,
                x + 25.0f * scale,
                y + 111.0f * scale,
                x + 49.0f * scale,
                y + 98.0f * scale,
                x + 62.0f * scale,
                y + 78.0f * scale};
  drawPolygon(cp, 7, canopy);
  drawTriangle(x - 62.0f * scale, y + 78.0f * scale, x - 25.0f * scale,
               y + 111.0f * scale, x - 20.0f * scale, y + 78.0f * scale,
               multiplyColor(canopy, 0.75f));
  drawTriangle(x - 20.0f * scale, y + 78.0f * scale, x, y + 116.0f * scale,
               x + 20.0f * scale, y + 78.0f * scale,
               multiplyColor(canopy, 1.14f));
  drawTriangle(x + 20.0f * scale, y + 78.0f * scale, x + 25.0f * scale,
               y + 111.0f * scale, x + 62.0f * scale, y + 78.0f * scale,
               multiplyColor(canopy, 0.75f));
  drawFilledCircle(x, y + 120.0f * scale, 3.5f * scale,
                   multiplyColor(canopy, 0.80f), 12);
}

void drawBeachChair(float x, float y, float scale, Color cloth) {
  drawLine(x, y, x + 22.0f * scale, y + 36.0f * scale, 4.0f * scale,
           makeColor(0.47f, 0.30f, 0.16f, 1.0f));
  drawLine(x + 22.0f * scale, y + 36.0f * scale, x + 54.0f * scale,
           y + 8.0f * scale, 4.0f * scale,
           makeColor(0.47f, 0.30f, 0.16f, 1.0f));
  drawLine(x + 9.0f * scale, y + 4.0f * scale, x + 48.0f * scale,
           y + 42.0f * scale, 4.0f * scale,
           makeColor(0.47f, 0.30f, 0.16f, 1.0f));
  float seat[] = {x + 8.0f * scale,  y + 9.0f * scale,  x + 21.0f * scale,
                  y + 36.0f * scale, x + 48.0f * scale, y + 41.0f * scale,
                  x + 48.0f * scale, y + 31.0f * scale, x + 22.0f * scale,
                  y + 27.0f * scale, x + 15.0f * scale, y + 8.0f * scale};
  drawPolygon(seat, 6, cloth);
}

void drawSandCastle(float x, float y, float scale) {
  Color sand = makeColor(0.74f, 0.55f, 0.32f, 1.0f),
        dark = multiplyColor(sand, 0.70f);
  Color light = multiplyColor(sand, 1.10f);
  drawQuad(x - 30.0f * scale, y, x + 30.0f * scale, y + 27.0f * scale, sand);
  drawQuad(x - 29.0f * scale, y + 1.0f * scale, x - 22.0f * scale,
           y + 27.0f * scale, light);
  drawQuad(x - 19.0f * scale, y + 27.0f * scale, x + 19.0f * scale,
           y + 51.0f * scale, sand);
  for (int i = 0; i < 4; ++i)
    drawQuad(x - 30.0f * scale + (float)i * 20.0f * scale, y + 27.0f * scale,
             x - 20.0f * scale + (float)i * 20.0f * scale, y + 36.0f * scale,
             sand);
  for (int i = 0; i < 3; ++i)
    drawQuad(x - 19.0f * scale + (float)i * 19.0f * scale, y + 51.0f * scale,
             x - 9.0f * scale + (float)i * 19.0f * scale, y + 60.0f * scale,
             sand);
  drawFilledEllipse(x, y + 25.0f * scale, 8.0f * scale, 12.0f * scale, dark,
                    20);
  drawLine(x + 19.0f * scale, y + 54.0f * scale, x + 19.0f * scale,
           y + 78.0f * scale, 2.0f * scale, dark);
  drawTriangle(x + 19.0f * scale, y + 78.0f * scale, x + 19.0f * scale,
               y + 66.0f * scale, x + 35.0f * scale, y + 72.0f * scale,
               makeColor(0.88f, 0.20f, 0.16f, 1.0f));
}

void drawLifeguardTower(float x, float y, float scale) {
  Color wood = makeColor(0.62f, 0.42f, 0.22f, 1.0f),
        red = makeColor(0.86f, 0.16f, 0.13f, 1.0f),
        cream = makeColor(0.97f, 0.91f, 0.74f, 1.0f);
  drawLine(x - 30.0f * scale, y, x - 20.0f * scale, y + 75.0f * scale,
           6.0f * scale, wood);
  drawLine(x + 30.0f * scale, y, x + 20.0f * scale, y + 75.0f * scale,
           6.0f * scale, wood);
  drawQuad(x - 36.0f * scale, y + 65.0f * scale, x + 36.0f * scale,
           y + 103.0f * scale, cream);
  drawQuad(x - 42.0f * scale, y + 101.0f * scale, x + 42.0f * scale,
           y + 112.0f * scale, red);
  drawQuad(x - 18.0f * scale, y + 71.0f * scale, x + 18.0f * scale,
           y + 99.0f * scale, makeColor(0.18f, 0.44f, 0.58f, 0.93f));
  drawLine(x - 36.0f * scale, y + 64.0f * scale, x + 36.0f * scale,
           y + 64.0f * scale, 3.0f * scale, wood);
  for (int i = 0; i < 6; ++i) {
    float px = x - 34.0f * scale + (float)i * 13.5f * scale;
    drawLine(px, y + 64.0f * scale, px, y + 77.0f * scale, 1.6f * scale, wood);
  }
  drawLine(x - 36.0f * scale, y + 77.0f * scale, x + 36.0f * scale,
           y + 77.0f * scale, 2.0f * scale, wood);
  drawText(x - 23.0f * scale, y + 87.0f * scale, GLUT_BITMAP_HELVETICA_10,
           "RESCUE", red);
  drawFilledCircle(x + 28.0f * scale, y + 86.0f * scale, 9.0f * scale, red, 20);
  drawFilledCircle(x + 28.0f * scale, y + 86.0f * scale, 4.0f * scale, cream,
                   18);
}

void drawRainbowBall(float x, float y, float r) {
  drawFilledCircle(x, y, r, makeColor(0.96f, 0.18f, 0.20f, 1.0f), 28);
  drawTriangle(x - r, y, x, y + r, x, y, makeColor(0.98f, 0.82f, 0.16f, 1.0f));
  drawTriangle(x, y + r, x + r, y, x, y, makeColor(0.18f, 0.72f, 0.28f, 1.0f));
  drawTriangle(x + r, y, x, y - r, x, y, makeColor(0.18f, 0.56f, 0.92f, 1.0f));
  drawTriangle(x, y - r, x - r, y, x, y, makeColor(0.72f, 0.28f, 0.90f, 1.0f));
  drawLine(x - r * 0.75f, y, x + r * 0.75f, y, 1.0f,
           makeColor(1.0f, 1.0f, 1.0f, 0.60f));
  drawLine(x, y - r * 0.75f, x, y + r * 0.75f, 1.0f,
           makeColor(1.0f, 1.0f, 1.0f, 0.60f));
  drawFilledCircle(x - r * 0.22f, y + r * 0.22f, r * 0.16f,
                   makeColor(1.0f, 1.0f, 1.0f, 0.55f), 10);
}

void drawBeachMat(float x, float y, float w, float h, Color c1, Color c2) {
  drawRoundedPanel(x, y, w, h, 4.0f, makeColor(0.93f, 0.85f, 0.68f, 0.20f));
  for (int i = 0; i < 5; ++i) {
    float sx = x + 4.0f + (float)i * (w - 8.0f) / 5.0f;
    drawQuad(sx, y + 3.0f, sx + (w - 8.0f) / 10.0f, y + h - 3.0f,
             (i % 2 == 0) ? c1 : c2);
  }
}

void drawSunbather(float x, float y, float scale, int faceRight, int onChair) {
  (void)faceRight;
  (void)onChair;
  int idx = ((int)(x * 0.1f)) % 5;
  if (idx < 0)
    idx += 5;

  /* --- skin & clothing variety --- */
  float skinTones[5][3] = {{0.92f, 0.75f, 0.58f},
                           {0.80f, 0.58f, 0.40f},
                           {0.62f, 0.40f, 0.26f},
                           {0.96f, 0.82f, 0.68f},
                           {0.70f, 0.48f, 0.30f}};
  Color skin =
      makeColor(skinTones[idx][0], skinTones[idx][1], skinTones[idx][2], 1.0f);
  Color skinD = multiplyColor(skin, 0.78f); /* shadow side */
  Color hair = (idx % 2 == 0) ? makeColor(0.09f, 0.06f, 0.04f, 1.0f)
                              : makeColor(0.50f, 0.32f, 0.12f, 1.0f);
  Color suitPalette[5] = {makeColor(0.94f, 0.30f, 0.42f, 1.0f),
                          makeColor(0.20f, 0.58f, 0.92f, 1.0f),
                          makeColor(0.94f, 0.74f, 0.14f, 1.0f),
                          makeColor(0.26f, 0.72f, 0.38f, 1.0f),
                          makeColor(0.68f, 0.28f, 0.86f, 1.0f)};
  Color suit = suitPalette[idx];
  Color suitD = multiplyColor(suit, 0.72f);
  Color shade = makeColor(0.0f, 0.0f, 0.0f, 0.15f);
  Color matA[5] = {makeColor(0.22f, 0.62f, 0.88f, 1.0f),
                   makeColor(0.94f, 0.38f, 0.36f, 1.0f),
                   makeColor(0.24f, 0.72f, 0.46f, 1.0f),
                   makeColor(0.96f, 0.70f, 0.18f, 1.0f),
                   makeColor(0.64f, 0.38f, 0.86f, 1.0f)};
  Color matB[5] = {makeColor(0.10f, 0.42f, 0.74f, 1.0f),
                   makeColor(0.98f, 0.72f, 0.26f, 1.0f),
                   makeColor(0.14f, 0.52f, 0.30f, 1.0f),
                   makeColor(0.92f, 0.34f, 0.18f, 1.0f),
                   makeColor(0.28f, 0.58f, 0.92f, 1.0f)};

  /* vertical beach mat (shorter, wider, plain color) */
  drawRoundedPanel(x - 24.0f * scale, y + 2.0f * scale, 48.0f * scale,
                   86.0f * scale, 4.0f, matA[idx]);

  glPushMatrix();
  glTranslatef(x, y + 26.0f * scale, 0.0f);
  glScalef(scale, scale, 1.0f);

  /* body shadow */
  drawFilledEllipse(0.0f, 19.0f, 14.0f, 36.0f, shade, 28);

  /* ---- COLOR PASS ---- */
  /* legs (half pants) */
  drawFilledEllipse(-4.0f, 10.0f, 4.8f, 10.0f, suitD, 20); // upper leg (shorts)
  drawFilledEllipse(-4.5f, -6.0f, 3.8f, 9.0f, skinD, 20);  // lower leg
  drawFilledEllipse(-5.0f, -16.0f, 3.0f, 4.0f, skinD, 14); // foot
  drawFilledEllipse(4.0f, 10.0f, 4.8f, 10.0f, suit, 20);   // upper leg (shorts)
  drawFilledEllipse(4.5f, -6.0f, 3.8f, 9.0f, skin, 20);
  drawFilledEllipse(5.0f, -16.0f, 3.0f, 4.0f, skin, 14);

  /* torso */
  drawFilledEllipse(0.0f, 29.0f, 9.5f, 16.0f, skin, 24);
  drawFilledEllipse(-2.0f, 29.0f, 8.5f, 15.0f, skinD, 24); // shading
  /* swimsuit / trunks */
  drawFilledEllipse(0.0f, 18.0f, 10.0f, 7.0f, suit, 20);
  drawFilledEllipse(-2.0f, 18.0f, 9.0f, 6.0f, suitD, 20);
  /* chest (male) */
  drawLine(-3.0f, 37.0f, -8.0f, 35.0f, 1.2f, skinD);
  drawLine(3.0f, 37.0f, 8.0f, 35.0f, 1.2f, skinD);

  /* arms */
  drawFilledEllipse(-11.0f, 28.0f, 3.5f, 9.0f, skinD, 18); // upper
  drawFilledEllipse(-12.5f, 13.0f, 3.0f, 8.0f, skinD, 18); // lower
  drawFilledCircle(-13.0f, 4.0f, 2.5f, skinD, 12);         // hand
  drawFilledEllipse(11.0f, 28.0f, 3.5f, 9.0f, skin, 18);
  drawFilledEllipse(12.5f, 13.0f, 3.0f, 8.0f, skin, 18);
  drawFilledCircle(13.0f, 4.0f, 2.5f, skin, 12);

  /* head & neck */
  drawLine(0.0f, 43.0f, 0.0f, 47.0f, 6.0f, skinD);      // neck
  drawFilledEllipse(0.0f, 52.0f, 8.0f, 9.0f, skin, 24); // head

  /* hair (short) */
  drawFilledEllipse(0.0f, 58.0f, 9.0f, 4.0f, hair, 22);

  /* sunglasses (seen from above) */
  Color glassFrame = makeColor(0.08f, 0.06f, 0.04f, 1.0f);
  Color glassTint = makeColor(0.06f, 0.08f, 0.12f, 0.82f);
  drawFilledEllipse(-3.5f, 52.0f, 3.2f, 2.5f, glassTint, 14);
  drawFilledEllipse(3.5f, 52.0f, 3.2f, 2.5f, glassTint, 14);
  drawLine(-6.0f, 52.0f, 6.0f, 52.0f, 1.2f, glassFrame);

  /* sunscreen bottle prop */
  float bx = 16.0f, by = 35.0f;
  drawRoundedPanel(bx - 2.5f, by - 5.0f, 5.0f, 10.0f, 2.0f,
                   makeColor(0.96f, 0.94f, 0.90f, 1.0f));
  drawQuad(bx - 2.0f, by - 1.0f, bx + 2.5f, by + 4.0f,
           makeColor(0.22f, 0.62f, 0.92f, 1.0f));

  glPopMatrix();
}

void drawShallowWalker(float x, float waterY, float scale, float phase,
                       Color shirt) {
  Color skin = makeColor(0.87f, 0.70f, 0.52f, 1.0f),
        shorts = makeColor(0.18f, 0.24f, 0.30f, 1.0f);
  Color skinD = multiplyColor(skin, 0.78f),
        shortsD = multiplyColor(shorts, 0.80f),
        shirtD = multiplyColor(shirt, 0.82f);

  glPushMatrix();
  glTranslatef(x, waterY, 0.0f);
  glScalef(scale, scale, 1.0f);

  float bob = fastSin(phase) * 2.0f;
  float w1 = fastSin(phase);
  float w2 = fastSin(phase + PI_F);

  /* submerged ripple */
  drawFilledEllipse(0.0f, 0.0f, 24.0f, 5.0f, makeColor(0.8f, 0.95f, 1.0f, 0.5f),
                    20);

  /* far arm (wading motion) */
  drawLine(5.0f, 38.0f + bob, 8.0f - w2 * 4.0f, 26.0f + bob, 4.0f, skinD);
  drawLine(8.0f - w2 * 4.0f, 26.0f + bob, 12.0f - w2 * 6.0f, 18.0f + bob, 3.5f,
           skinD);

  /* far leg (wading in water, cuts off under waterY) */
  float k2x = 3.0f + w2 * 5.0f,
        k2y = 12.0f + bob + ((w2 < 0) ? w2 * 3.0f : 0.0f);
  float f2x = 3.0f + w2 * 8.0f, f2y = -2.0f + bob;
  drawLine(2.0f, 22.0f + bob, k2x, k2y, 6.0f, shortsD);
  drawLine(k2x, k2y, f2x, f2y, 5.0f, skinD);

  /* torso */
  drawFilledEllipse(0.0f, 30.0f + bob, 10.0f, 14.0f, shirt, 24);
  drawFilledEllipse(-2.0f, 30.0f + bob, 8.5f, 13.0f, shirtD, 24);

  /* near leg */
  float k1x = -1.0f + w1 * 5.0f,
        k1y = 12.0f + bob + ((w1 < 0) ? w1 * 3.0f : 0.0f);
  float f1x = -1.0f + w1 * 8.0f, f1y = -2.0f + bob;
  drawLine(-1.0f, 22.0f + bob, k1x, k1y, 6.0f, shorts);
  drawLine(k1x, k1y, f1x, f1y, 5.0f, skin);

  /* near arm */
  drawLine(-3.0f, 38.0f + bob, -6.0f - w1 * 4.0f, 26.0f + bob, 4.5f, skin);
  drawLine(-6.0f - w1 * 4.0f, 26.0f + bob, -10.0f - w1 * 6.0f, 18.0f + bob,
           4.0f, skin);

  /* neck */
  drawLine(0.0f, 42.0f + bob, 0.0f, 48.0f + bob, 5.0f, skinD);

  /* head */
  drawFilledEllipse(1.0f, 56.0f + bob, 8.5f, 10.5f, skin, 24);
  drawFilledCircle(6.0f, 57.0f + bob, 1.2f,
                   makeColor(0.05f, 0.04f, 0.03f, 1.0f), 8); // eye
  /* hair */
  drawFilledEllipse(0.0f, 63.0f + bob, 9.0f, 4.5f,
                    makeColor(0.1f, 0.07f, 0.05f, 1.0f), 22);

  glPopMatrix();
}

void drawStormBarrier() {
  float open = smoothStep(0.08f, 0.45f, surgeLevel);
  float wallH = 4.0f + open * 62.0f;
  Color wall = makeColor(0.27f, 0.30f, 0.34f, 0.98f),
        dark = makeColor(0.15f, 0.17f, 0.19f, 1.0f);
  Color cautionYellow = makeColor(0.95f, 0.85f, 0.15f, 1.0f);
  for (int i = 0; i < 20; ++i) {
    float x = (float)i * 82.0f;
    drawQuad(x, 304.0f, x + 72.0f, 304.0f + wallH, wall);

    /* Caution yellow and black stripes */
    if (wallH > 20.0f) {
      float bandY = 304.0f + wallH - 16.0f;
      drawQuad(x, bandY, x + 72.0f, bandY + 10.0f, cautionYellow);
      for (int j = 0; j < 6; ++j) {
        float sx = x + j * 12.0f;
        float stripe[] = {sx,        bandY,         sx + 4.0f, bandY,
                          sx + 8.0f, bandY + 10.0f, sx + 4.0f, bandY + 10.0f};
        drawPolygon(stripe, 4, dark);
      }
    }

    drawQuad(x, 304.0f + wallH - 4.0f, x + 72.0f, 304.0f + wallH, dark);
    drawQuad(x + 72.0f, 304.0f, x + 82.0f, 304.0f + wallH + 12.0f, dark);
  }
}

/* ============================================================
   PEOPLE
   ============================================================ */
void drawPersonFigure(float x, float y, float scale, int dir, float phase,
                      Color shirt, int style, int umbrella) {
  float skt[4] = {0.92f, 0.78f, 0.62f, 0.50f};
  float st = skt[style % 4];
  Color skin = makeColor(st, st * 0.76f, st * 0.58f, 1.0f);
  Color hair = makeColor(0.07f + 0.06f * (float)(style % 3),
                         0.050f + 0.02f * (float)(style % 2), 0.030f, 1.0f);
  Color pants = (style % 2 == 0) ? makeColor(0.09f, 0.16f, 0.24f, 1.0f)
                                 : makeColor(0.20f, 0.18f, 0.15f, 1.0f);
  Color shoe = makeColor(0.06f, 0.07f, 0.08f, 1.0f);
  Color skinD = multiplyColor(skin, 0.78f);
  Color pantsD = multiplyColor(pants, 0.80f);
  Color shirtD = multiplyColor(shirt, 0.82f);

  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef((float)dir * scale, scale, 1.0f);
  float w1 = fastSin(phase);
  float w2 = fastSin(phase + PI_F);

  /* far arm */
  drawLine(3.0f, 25.0f, 5.0f - w2 * 7.0f, 13.0f, 4.0f, skinD);
  drawLine(5.0f - w2 * 7.0f, 13.0f, 7.0f - w2 * 12.0f, 1.0f, 3.5f, skinD);

  /* far leg */
  float k2x = 3.0f + w2 * 9.0f, k2y = -10.0f + ((w2 < 0) ? w2 * 5.0f : 0.0f);
  float f2x = 3.0f + w2 * 15.0f, f2y = -27.0f + ((w2 < 0) ? w2 * 8.0f : 0.0f);
  drawLine(2.0f, 4.0f, k2x, k2y, 6.0f, pantsD);
  drawLine(k2x, k2y, f2x, f2y, 5.0f, (style % 3 == 0) ? pantsD : skinD);
  drawFilledEllipse(f2x - 1.0f, f2y - 1.5f, 5.5f, 2.5f, shoe, 12);

  /* torso */
  if (style == 3) {
    float dr[] = {-12.0f, 30.0f, 10.0f, 30.0f, 14.0f, 0.0f, -16.0f, 0.0f};
    drawPolygon(dr, 4, shirtD);
  } else {
    drawFilledEllipse(0.0f, 17.0f, 9.5f, 14.0f, shirt, 24);
    drawFilledEllipse(-2.0f, 17.0f, 8.0f, 13.0f, shirtD, 24);
  }

  /* near leg */
  float k1x = -1.0f + w1 * 9.0f, k1y = -10.0f + ((w1 < 0) ? w1 * 5.0f : 0.0f);
  float f1x = -1.0f + w1 * 15.0f, f1y = -27.0f + ((w1 < 0) ? w1 * 8.0f : 0.0f);
  drawLine(-1.0f, 4.0f, k1x, k1y, 6.0f, pants);
  drawLine(k1x, k1y, f1x, f1y, 5.0f, (style % 3 == 0) ? pants : skin);
  drawFilledEllipse(f1x - 1.0f, f1y - 1.5f, 5.5f, 2.5f, shoe, 12);

  /* near arm */
  drawLine(-3.0f, 25.0f, -5.0f - w1 * 7.0f, 13.0f, 4.5f, skin);
  drawLine(-5.0f - w1 * 7.0f, 13.0f, -7.0f - w1 * 12.0f, 1.0f, 4.0f, skin);

  /* neck */
  drawLine(0.0f, 28.0f, 0.0f, 36.0f, 5.0f, skinD);

  /* head */
  drawFilledEllipse(1.0f, 43.0f, 8.5f, 10.5f, skin, 24);
  drawFilledCircle(6.0f, 44.0f, 1.2f, makeColor(0.05f, 0.04f, 0.03f, 1.0f),
                   8); // eye
  /* hair */
  drawFilledEllipse(0.0f, 51.0f, 9.0f, 4.5f, hair, 22);
  if (style % 2 == 1)
    drawFilledEllipse(-4.0f, 43.0f, 4.5f, 9.5f, hair, 16); // long hair back

  if (umbrella) {
    drawLine(17.0f, 8.0f, 17.0f, 73.0f, 2.0f,
             makeColor(0.20f, 0.21f, 0.22f, 1.0f));
    Color uc = (style % 2 == 0) ? makeColor(0.14f, 0.52f, 0.78f, 1.0f)
                                : makeColor(0.84f, 0.22f, 0.24f, 1.0f);
    float up[] = {-30.0f, 67.0f, -14.0f, 82.0f, 4.0f,
                  88.0f,  22.0f, 82.0f,  38.0f, 67.0f};
    drawPolygon(up, 5, uc);
    drawLine(4.0f, 88.0f, 4.0f, 67.0f, 1.2f, multiplyColor(uc, 0.64f));
  }
  glPopMatrix();
}

void drawPeople() {
  if (rainIntensity > 0.18f || surgeLevel > 0.14f)
    return;
  int vis = ACTIVE_PEOPLE;
  for (int i = 0; i < vis; ++i) {
    /* Remove the specific large person in the green dress */
    if (people[i].style == 3 && people[i].scale > 0.7f &&
        people[i].shirtG > people[i].shirtR &&
        people[i].shirtG > people[i].shirtB)
      continue;

    Color shirt =
        makeColor(people[i].shirtR, people[i].shirtG, people[i].shirtB, 1.0f);
    float bob = absoluteValue(fastSin(people[i].phase)) * 1.8f;
    drawPersonFigure(people[i].x, people[i].y + bob, people[i].scale,
                     people[i].direction, people[i].phase, shirt,
                     people[i].style, (rainIntensity > 0.18f) ? 1 : 0);
  }
}

void drawSwimmer(float x, float y, float scale, float phase, Color shirt) {
  Color skin = makeColor(0.84f, 0.63f, 0.44f, 1.0f);
  Color skinD = multiplyColor(skin, 0.75f);
  Color shirtD = multiplyColor(shirt, 0.80f);
  Color hair = makeColor(0.07f, 0.05f, 0.03f, 1.0f);

  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef(scale, scale, 1.0f);

  /* splash / ripple under swimmer */
  drawFilledEllipse(0.0f, 0.0f, 22.0f, 6.0f, makeColor(0.9f, 0.95f, 1.0f, 0.4f),
                    18);

  float arm = fastSin(phase);

  /* submerged torso */
  drawFilledEllipse(0.0f, 4.0f, 10.0f, 6.0f, shirt, 20);
  drawFilledEllipse(0.0f, 2.0f, 11.0f, 4.0f, shirtD, 20);

  /* red floaty tube around swimmer */
  drawCircleOutline(0.0f, 6.0f, 12.0f, 5.5f,
                    makeColor(0.88f, 0.20f, 0.20f, 1.0f), 24);

  /* left arm (freestyle stroke) */
  float lShoulderX = -8.0f, lShoulderY = 6.0f;
  float lElbowX = lShoulderX - 8.0f + arm * 6.0f,
        lElbowY = lShoulderY + 4.0f + arm * 8.0f;
  float lHandX = lElbowX - 6.0f, lHandY = lElbowY - 4.0f + arm * 6.0f;
  drawLine(lShoulderX, lShoulderY, lElbowX, lElbowY, 4.5f, skinD);
  drawLine(lElbowX, lElbowY, lHandX, lHandY, 4.0f, skinD);

  /* right arm */
  float rShoulderX = 8.0f, rShoulderY = 6.0f;
  float rElbowX = rShoulderX + 8.0f + arm * 6.0f,
        rElbowY = rShoulderY + 4.0f - arm * 8.0f;
  float rHandX = rElbowX + 6.0f, rHandY = rElbowY - 4.0f - arm * 6.0f;
  drawLine(rShoulderX, rShoulderY, rElbowX, rElbowY, 4.5f, skin);
  drawLine(rElbowX, rElbowY, rHandX, rHandY, 4.0f, skin);

  /* neck */
  drawLine(0.0f, 6.0f, 0.0f, 10.0f, 5.0f, skinD);

  /* head */
  drawFilledEllipse(0.0f, 14.0f, 7.5f, 8.5f, skin, 20);
  drawFilledEllipse(0.0f, 19.0f, 8.0f, 4.0f, hair, 18);

  /* water splashes from hands */
  for (int i = 0; i < 4; ++i) {
    if (arm > 0.5f)
      drawFilledCircle(rHandX + (float)i * 2.0f, rHandY - 2.0f, 1.5f,
                       makeColor(1.0f, 1.0f, 1.0f, 0.6f), 8);
    if (arm < -0.5f)
      drawFilledCircle(lHandX - (float)i * 2.0f, lHandY - 2.0f, 1.5f,
                       makeColor(1.0f, 1.0f, 1.0f, 0.6f), 8);
  }
  glPopMatrix();
}

void drawStarfish(float x, float y, float scale) {
  Color sf = makeColor(0.95f, 0.45f, 0.35f, 1.0f);
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef(scale, scale, 1.0f);
  for (int i = 0; i < 5; ++i) {
    glRotatef(72.0f, 0.0f, 0.0f, 1.0f);
    drawFilledEllipse(0.0f, 4.0f, 1.5f, 5.0f, sf, 10);
  }
  drawFilledCircle(0.0f, 0.0f, 2.5f, sf, 12);
  glPopMatrix();
}

void drawSeashell(float x, float y, float scale) {
  Color shell = makeColor(0.96f, 0.92f, 0.85f, 1.0f);
  Color lineC = makeColor(0.80f, 0.70f, 0.60f, 1.0f);
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glScalef(scale, scale, 1.0f);
  drawFilledEllipse(0.0f, 0.0f, 4.0f, 3.0f, shell, 16);
  drawFilledCircle(-2.0f, 0.0f, 1.5f, shell, 10);
  drawLine(0.0f, -2.0f, 0.0f, 2.0f, 1.0f, lineC);
  drawLine(-1.0f, -1.5f, -1.0f, 1.5f, 1.0f, lineC);
  drawLine(1.0f, -1.5f, 1.0f, 1.5f, 1.0f, lineC);
  glPopMatrix();
}

void drawBeachDetails() {
  drawFootprints(115.0f, 246.0f, 9, 21.0f, 1);
  drawFootprints(1310.0f, 260.0f, 8, 20.0f, -1);
  drawFootprints(700.0f, 240.0f, 6, 18.0f, 1);

  drawBeachUmbrella(335.0f, 218.0f, 0.70f,
                    makeColor(0.13f, 0.56f, 0.74f, 1.0f));
  drawBeachChair(290.0f, 218.0f, 0.70f, makeColor(0.94f, 0.80f, 0.36f, 1.0f));
  drawBeachChair(350.0f, 218.0f, 0.70f, makeColor(0.94f, 0.40f, 0.28f, 1.0f));

  drawBeachUmbrella(1170.0f, 222.0f, 0.62f,
                    makeColor(0.94f, 0.36f, 0.26f, 1.0f));
  drawBeachChair(1132.0f, 220.0f, 0.64f, makeColor(0.14f, 0.56f, 0.74f, 1.0f));
  drawBeachChair(1190.0f, 220.0f, 0.64f, makeColor(0.95f, 0.84f, 0.36f, 1.0f));

  drawSandCastle(560.0f, 220.0f, 0.65f);
  drawLifeguardTower(1430.0f, 215.0f, 0.70f);

  drawRainbowBall(770.0f, 254.0f, 13.0f);
  drawRainbowBall(1010.0f, 210.0f, 9.0f);
  drawRainbowBall(470.0f, 205.0f, 8.0f);

  /* beach items */
  drawStarfish(400.0f, 212.0f, 0.8f);
  drawStarfish(850.0f, 208.0f, 0.7f);
  drawStarfish(1280.0f, 214.0f, 0.9f);
  drawSeashell(420.0f, 210.0f, 0.8f);
  drawSeashell(600.0f, 215.0f, 0.7f);
  drawSeashell(900.0f, 209.0f, 0.9f);
  drawSeashell(1320.0f, 212.0f, 0.8f);

  if (rainIntensity < 0.18f && surgeLevel < 0.14f) {
    drawSunbather(175.0f, 212.0f, 0.82f, 1, 0);
    drawSunbather(255.0f, 214.0f, 0.80f, 0, 1);
    drawSunbather(1115.0f, 215.0f, 0.82f, 1, 0);
    drawSunbather(1238.0f, 214.0f, 0.80f, 0, 1);
    drawSunbather(1365.0f, 216.0f, 0.78f, 1, 0);
  }
}

float waterSurfaceY() { return 212.0f + surgeLevel * 112.0f; }

/* ============================================================
   WATER BODY
   ============================================================ */
Color waterColorAt(float t) {
  float d = getDaylight(), sunset = getSunsetAmount();
  Color nD = makeColor(0.015f, 0.080f, 0.130f, 1.0f),
        nS = makeColor(0.030f, 0.170f, 0.230f, 1.0f);
  Color dD = makeColor(0.030f, 0.285f, 0.460f, 1.0f),
        dS = makeColor(0.10f, 0.560f, 0.680f, 1.0f);
  Color c = blendColor(blendColor(nD, dD, d), blendColor(nS, dS, d), t);
  c = blendColor(c, makeColor(0.44f, 0.30f, 0.34f, 1.0f), sunset * 0.19f * t);
  c = blendColor(c, makeColor(0.07f, 0.12f, 0.15f, 1.0f),
                 stormIntensity * 0.72f);
  return c;
}

float waveHeight(float x, float bY, float amp, float freq, float phase) {
  return bY + fastSin(x * freq + phase) * amp +
         fastSin(x * freq * 1.73f - phase * 1.31f) * amp * 0.32f +
         fastSin(x * freq * 0.47f + phase * 0.62f) * amp * 0.24f;
}

void drawWaterBody() {
  float topY = waterSurfaceY(), d = getDaylight(), night = 1.0f - d,
        sunset = getSunsetAmount();

  /* water depth gradient */
  const int strips = 40;
  for (int i = 0; i < strips; ++i) {
    float t1 = (float)i / (float)strips, t2 = (float)(i + 1) / (float)strips;
    drawGradientQuad(0.0f, t1 * topY, WORLD_W, t2 * topY, waterColorAt(t1),
                     waterColorAt(t2));
  }

  /* subsurface glow near surface */
  Color sg = blendColor(makeColor(0.15f, 0.55f, 0.72f, 0.0f),
                        makeColor(0.22f, 0.68f, 0.82f, 0.12f * d), d);
  drawGradientQuad(0.0f, topY - 20.0f, WORLD_W, topY, sg,
                   makeColor(sg.r, sg.g, sg.b, 0.0f));

  /* sun/moon path reflection */
  float angle = dayPhase * TWO_PI_F - PI_F,
        srcX = WORLD_W * 0.5f + fastCos(angle) * 600.0f;
  Color ref = blendColor(makeColor(0.64f, 0.80f, 1.0f, 0.20f),
                         makeColor(1.0f, 0.78f, 0.28f, 0.25f), d);
  ref = blendColor(ref, makeColor(1.0f, 0.48f, 0.26f, 0.28f), sunset);
  ref.a *= (1.0f - stormIntensity * 0.78f);
  for (int i = 0; i < 38; ++i) {
    float t = (float)i / 37.0f, y = topY * (0.10f + t * 0.82f);
    float spread = 38.0f + (1.0f - t) * 130.0f,
          offset = fastSin((float)i * 2.1f + wavePhase) * 24.0f;
    float width = spread * (0.35f + deterministicNoise(i + 99) * 0.65f);
    drawLine(srcX - width + offset, y, srcX + width + offset, y,
             1.0f + t * 2.2f, ref);
  }

  /* ocean wave lines */
  for (int band = 0; band < 16; ++band) {
    float t = (float)band / 15.0f, bY = 18.0f + t * (topY - 32.0f);
    float amp = (2.2f + t * 3.6f) * (1.0f + stormIntensity * 2.3f),
          freq = 0.010f + t * 0.005f;
    float phase = wavePhase * (0.55f + t * 0.75f) + (float)band * 0.7f;
    Color lc = blendColor(makeColor(0.20f, 0.60f, 0.76f, 0.22f),
                          makeColor(0.72f, 0.92f, 0.97f, 0.38f), d);
    lc = blendColor(lc, makeColor(0.44f, 0.58f, 0.62f, 0.36f),
                    stormIntensity * 0.70f);
    glLineWidth(1.0f + t * 1.6f + stormIntensity * 1.4f);
    useColor(lc);
    glBegin(GL_LINE_STRIP);
    for (int seg = 0; seg <= 100; ++seg) {
      float x = (float)seg * WORLD_W / 100.0f;
      glVertex2f(x, waveHeight(x, bY, amp, freq, phase));
    }
    glEnd();
  }

  /* shore break + foam */
  float sAmp = 4.5f + stormIntensity * 14.0f, sBase = topY - 3.0f;
  Color foam = makeColor(0.90f, 0.97f, 0.96f, 0.72f + stormIntensity * 0.20f);
  glLineWidth(5.5f + stormIntensity * 4.5f);
  useColor(foam);
  glBegin(GL_LINE_STRIP);
  for (int seg = 0; seg <= 130; ++seg) {
    float x = (float)seg * WORLD_W / 130.0f;
    glVertex2f(x, waveHeight(x, sBase, sAmp, 0.013f, wavePhase * 1.25f));
  }
  glEnd();

  /* foam bubble dots */
  for (int i = 0; i < 140; ++i) {
    float x = deterministicNoise(i * 7 + 4) * WORLD_W;
    float lw = waveHeight(x, sBase, sAmp, 0.013f, wavePhase * 1.25f);
    float y = lw - deterministicNoise(i * 7 + 5) * 14.0f;
    drawFilledCircle(x, y, 1.0f + deterministicNoise(i * 7 + 6) * 3.0f,
                     makeColor(0.92f, 0.98f, 0.97f, 0.34f), 12);
  }

  /* caustics shimmer */
  float ca = d * 0.18f * (1.0f - stormIntensity);
  if (ca > 0.01f) {
    for (int i = 0; i < 40; ++i) {
      float cx = deterministicNoise(i * 4 + 200) * WORLD_W,
            cy = topY * (0.05f + deterministicNoise(i * 4 + 201) * 0.18f);
      float cs = fastSin(wavePhase * 2.0f + (float)i) * 12.0f,
            cw = 8.0f + deterministicNoise(i * 4 + 202) * 22.0f;
      drawLine(cx + cs, cy, cx + cw + cs, cy, 1.0f,
               makeColor(0.72f, 0.92f, 1.0f, ca));
    }
  }

  /* storm surge overlay */
  if (surgeLevel > 0.10f) {
    float fa = surgeLevel * 0.42f;
    drawGradientQuad(0.0f, 292.0f, WORLD_W, 355.0f + surgeLevel * 28.0f,
                     makeColor(0.05f, 0.28f, 0.38f, fa),
                     makeColor(0.10f, 0.43f, 0.52f, fa * 0.35f));
    for (int i = 0; i < 14; ++i) {
      float x = (float)i * 125.0f + fastSin(wavePhase + (float)i) * 20.0f;
      drawLine(x, 320.0f + surgeLevel * 17.0f, x + 65.0f,
               321.0f + surgeLevel * 17.0f, 2.0f,
               makeColor(0.70f, 0.88f, 0.91f, fa * 0.65f));
    }
  }

  /* moonlight shimmer */
  if (night > 0.15f) {
    Color ms =
        makeColor(0.70f, 0.84f, 1.0f, night * 0.19f * (1.0f - stormIntensity));
    float mX = WORLD_W - srcX;
    for (int i = 0; i < 26; ++i) {
      float y = 20.0f + (float)i * topY / 28.0f,
            width = 22.0f + (float)i * 2.6f;
      float wig = fastSin(wavePhase * 0.8f + (float)i) * 19.0f;
      drawLine(mX - width + wig, y, mX + width + wig, y, 1.4f, ms);
    }
  }
}

void drawForegroundFloodOverlay() {
  if (surgeLevel <= 0.08f)
    return;
  float topY = waterSurfaceY();
  float coverTop = minimumValue(topY + 26.0f + surgeLevel * 10.0f, 336.0f);
  Color fillTop = makeColor(0.10f, 0.45f, 0.60f, 0.16f + surgeLevel * 0.12f);
  Color fillBot = makeColor(0.06f, 0.20f, 0.27f, 0.32f + surgeLevel * 0.16f);
  drawGradientQuad(0.0f, 0.0f, WORLD_W, coverTop, fillBot, fillTop);
  for (int i = 0; i < 12; ++i) {
    float y = 14.0f + (float)i * (coverTop - 22.0f) / 11.0f;
    float w = 1.6f + (float)(i % 3) * 0.4f;
    Color lc = makeColor(0.78f, 0.93f, 0.96f, 0.12f + surgeLevel * 0.10f);
    glLineWidth(w);
    useColor(lc);
    glBegin(GL_LINE_STRIP);
    for (int seg = 0; seg <= 96; ++seg) {
      float x = (float)seg * WORLD_W / 96.0f;
      glVertex2f(x, waveHeight(x, y, 2.0f + surgeLevel * 3.0f, 0.012f,
                               wavePhase * 1.15f + (float)i * 0.33f));
    }
    glEnd();
  }
}

/* ============================================================
   BOATS
   ============================================================ */
void drawSailBoat(float x, float y, float scale, int dir, float phase) {
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glRotatef(fastSin(phase) * (1.5f + stormIntensity * 5.0f), 0.0f, 0.0f, 1.0f);
  glScalef((float)dir * scale, scale, 1.0f);

  /* sleek recreational sailboat */
  float hull[] = {-48.0f, 0.0f, 53.0f, 0.0f, 35.0f, -17.0f, -34.0f, -17.0f};
  drawPolygon(hull, 4, makeColor(0.93f, 0.94f, 0.92f, 1.0f));
  drawQuad(-43.0f, -6.0f, 45.0f, -2.0f, makeColor(0.10f, 0.38f, 0.58f, 1.0f));
  drawQuad(-32.0f, -16.0f, 31.0f, -13.0f, makeColor(0.84f, 0.25f, 0.16f, 1.0f));
  drawFilledCircle(-19.0f, -7.0f, 3.6f, makeColor(0.18f, 0.27f, 0.32f, 1.0f),
                   14);
  drawFilledCircle(-7.0f, -7.0f, 3.6f, makeColor(0.18f, 0.27f, 0.32f, 1.0f),
                   14);

  drawLine(0.0f, -1.0f, 0.0f, 78.0f, 2.8f,
           makeColor(0.26f, 0.22f, 0.18f, 1.0f));
  drawTriangle(3.0f, 73.0f, 3.0f, 8.0f, 45.0f, 17.0f,
               makeColor(0.97f, 0.95f, 0.86f, 0.98f));
  drawTriangle(-3.0f, 64.0f, -3.0f, 10.0f, -35.0f, 20.0f,
               makeColor(0.18f, 0.56f, 0.76f, 0.96f));
  drawLine(0.0f, 78.0f, 27.0f, 78.0f, 1.6f,
           makeColor(0.22f, 0.20f, 0.18f, 1.0f));
  drawTriangle(27.0f, 78.0f, 27.0f, 67.0f, 43.0f, 72.5f,
               makeColor(0.92f, 0.19f, 0.16f, 1.0f));

  drawLine(-48.0f, -19.0f, -88.0f, -22.0f, 2.2f,
           makeColor(0.90f, 0.97f, 0.98f, 0.54f));
  glPopMatrix();
}

void drawFishingBoat(float x, float y, float scale, int dir, float phase) {
  float d = getDaylight(), night = 1.0f - d;
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glRotatef(fastSin(phase) * (1.2f + stormIntensity * 4.6f), 0.0f, 0.0f, 1.0f);
  glScalef((float)dir * scale, scale, 1.0f);

  /* modern cabin cruiser / utility boat */
  float hull[] = {-60.0f, 0.0f, 66.0f, 0.0f, 43.0f, -22.0f, -45.0f, -22.0f};
  drawPolygon(hull, 4, makeColor(0.10f, 0.20f, 0.27f, 1.0f));
  drawQuad(-54.0f, -7.0f, 57.0f, -2.0f, makeColor(0.90f, 0.28f, 0.18f, 1.0f));
  drawQuad(-46.0f, -21.0f, 38.0f, -18.0f, makeColor(0.04f, 0.08f, 0.11f, 1.0f));

  float cabin[] = {-23.0f, 1.0f, 40.0f, 1.0f, 25.0f, 29.0f, -10.0f, 29.0f};
  drawPolygon(cabin, 4, makeColor(0.92f, 0.93f, 0.90f, 1.0f));
  drawQuad(-6.0f, 11.0f, 28.0f, 25.0f, makeColor(0.13f, 0.39f, 0.55f, 0.96f));
  drawLine(10.0f, 11.0f, 10.0f, 25.0f, 1.2f,
           makeColor(0.78f, 0.90f, 0.94f, 0.70f));
  drawQuad(-17.0f, 29.0f, 33.0f, 34.0f, makeColor(0.20f, 0.26f, 0.30f, 1.0f));
  drawLine(7.0f, 34.0f, 7.0f, 48.0f, 1.8f,
           makeColor(0.18f, 0.20f, 0.22f, 1.0f));
  drawFilledEllipse(7.0f, 50.0f, 9.0f, 2.8f,
                    makeColor(0.70f, 0.74f, 0.76f, 1.0f), 16);

  for (int i = 0; i < 4; ++i) {
    drawFilledCircle(-35.0f + (float)i * 17.0f, -8.0f, 4.1f,
                     makeColor(0.92f, 0.94f, 0.92f, 1.0f), 16);
    drawCircleOutline(-35.0f + (float)i * 17.0f, -8.0f, 4.2f, 1.0f,
                      makeColor(0.12f, 0.24f, 0.30f, 1.0f), 16);
  }
  drawFilledCircle(48.0f, 11.0f, 3.3f,
                   makeColor(1.0f, 0.80f, 0.28f, 0.55f + night * 0.45f), 14);
  drawLine(-60.0f, -24.0f, -104.0f, -27.0f, 2.4f,
           makeColor(0.90f, 0.97f, 0.98f, 0.58f));
  glPopMatrix();
}

void drawCargoShip(float x, float y, float scale, int dir, float phase) {
  float d = getDaylight();
  float night = 1.0f - d;
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glRotatef(fastSin(phase) * (0.28f + stormIntensity * 0.75f), 0.0f, 0.0f,
            1.0f);
  glScalef((float)dir * scale, scale, 1.0f);

  /* ===== LUXURY SUPER YACHT (Business / VIP Ferry) ===== */
  Color shadow = makeColor(0.02f, 0.03f, 0.05f, 0.72f);
  Color hullNav = makeColor(0.04f, 0.08f, 0.15f, 1.0f);    /* deep navy hull */
  Color hullMid = makeColor(0.10f, 0.16f, 0.26f, 1.0f);    /* hull mid tone  */
  Color hullHi = makeColor(0.22f, 0.30f, 0.44f, 1.0f);     /* hull highlight */
  Color hullLine = makeColor(0.86f, 0.76f, 0.38f, 1.0f);   /* gold stripe    */
  Color cabinWhite = makeColor(0.95f, 0.96f, 0.97f, 1.0f); /* superstructure */
  Color cabinShd = makeColor(0.80f, 0.82f, 0.86f, 1.0f);   /* cabin shadow   */
  Color deckTeak = makeColor(0.70f, 0.48f, 0.25f, 1.0f);   /* teak deck      */
  Color deckDark = makeColor(0.55f, 0.36f, 0.16f, 1.0f);   /* teak dark      */
  Color glassC =
      makeColor(0.40f, 0.70f, 0.90f, 1.0f); /* basic solid blue glass */
  Color chrome = makeColor(0.84f, 0.88f, 0.92f, 1.0f);
  Color goldAcc = makeColor(0.90f, 0.74f, 0.28f, 1.0f);
  Color flagRed = makeColor(0.90f, 0.16f, 0.14f, 1.0f);

  /* water shadow */
  float sh[] = {-155.0f, -8.0f, 156.0f, -8.0f, 130.0f, -42.0f, -126.0f, -42.0f};
  drawPolygon(sh, 4, shadow);

  /* ---- HULL ---- */
  float hull[] = {-158.0f, 0.0f, 128.0f, 0.0f, 96.0f, -38.0f, -128.0f, -38.0f};
  drawPolygon(hull, 4, hullNav);
  /* hull mid gloss band */
  float hMid[] = {-130.0f, -4.0f,  110.0f,  -4.0f,
                  88.0f,   -28.0f, -108.0f, -28.0f};
  drawPolygon(hMid, 4, hullMid);
  /* hull highlight (upper edge reflection) */
  drawLine(-148.0f, -4.0f, 120.0f, -4.0f, 3.0f, hullHi);
  /* gold waterline stripe */
  drawLine(-148.0f, -8.0f, 122.0f, -8.0f, 3.0f, hullLine);
  drawLine(-146.0f, -12.0f, 120.0f, -12.0f, 1.4f,
           makeColor(0.72f, 0.62f, 0.26f, 0.70f));
  /* bow sharp tip accent */
  float bowAccent[] = {96.0f,  -2.0f, 128.0f, 0.0f,
                       128.0f, -4.0f, 96.0f,  -10.0f};
  drawPolygon(bowAccent, 4, makeColor(0.18f, 0.26f, 0.38f, 1.0f));
  /* hull chrome rail at waterline */
  drawLine(-155.0f, 0.0f, 128.0f, 0.0f, 2.0f, chrome);
  /* portholes */
  for (int i = 0; i < 7; ++i) {
    float px = -110.0f + (float)i * 30.0f;
    drawFilledCircle(px, -21.0f, 5.8f, makeColor(0.12f, 0.22f, 0.32f, 1.0f),
                     18);
    drawCircleOutline(px, -21.0f, 5.8f, 1.2f, chrome, 18);
    drawFilledCircle(px, -21.0f, 3.5f, makeColor(0.40f, 0.70f, 0.90f, 1.0f),
                     14);
  }
  /* stern anchor & mooring cleats */
  drawFilledCircle(-148.0f, -18.0f, 5.0f, makeColor(0.32f, 0.36f, 0.40f, 1.0f),
                   14);
  drawCircleOutline(-148.0f, -18.0f, 5.2f, 1.2f, chrome, 14);

  /* ---- MAIN DECK (teak) ---- */
  float deckMain[] = {-100.0f, 0.0f, 98.0f, 0.0f, 86.0f, 10.0f, -98.0f, 10.0f};
  drawPolygon(deckMain, 4, deckTeak);
  /* teak planks */
  for (int p = 0; p < 9; ++p) {
    float dly = -98.0f + (float)p * 22.0f;
    drawLine(dly, 0.5f, dly, 9.5f, 0.9f, deckDark);
  }
  drawLine(-98.0f, 5.0f, 86.0f, 5.0f, 0.8f, deckDark);

  /* ---- CABIN DECK 1 (lower superstructure) ---- */
  float cab1[] = {-88.0f, 10.0f, 86.0f, 10.0f, 74.0f, 40.0f, -80.0f, 40.0f};
  drawPolygon(cab1, 4, cabinWhite);
  /* side shadow */
  float cab1Shd[] = {-88.0f, 10.0f, -80.0f, 40.0f, -88.0f, 40.0f};
  drawPolygon(cab1Shd, 3, cabinShd);
  /* windows deck 1 — large panoramic */
  for (int i = 0; i < 7; ++i) {
    float wx = -72.0f + (float)i * 19.5f;
    drawRoundedPanel(wx, 17.0f, 14.5f, 14.0f, 2.5f,
                     makeColor(0.12f, 0.18f, 0.22f, 1.0f));
    drawRoundedPanel(wx + 1.2f, 18.2f, 12.0f, 11.5f, 2.0f, glassC);
  }
  /* large front bridge windows */
  drawRoundedPanel(48.0f, 16.0f, 22.0f, 16.5f, 3.0f,
                   makeColor(0.10f, 0.16f, 0.20f, 1.0f));
  drawRoundedPanel(49.5f, 17.2f, 19.0f, 14.0f, 2.5f, glassC);
  /* chrome railing deck 1 */
  drawLine(-80.0f, 40.0f, 74.0f, 40.0f, 2.0f, chrome);
  for (int i = 0; i < 16; ++i) {
    float px = -78.0f + (float)i * 9.5f;
    drawLine(px, 31.5f, px, 40.0f, 1.0f, chrome);
  }
  /* deck 1 stripe accent */
  drawLine(-88.0f, 13.5f, 86.0f, 13.5f, 2.5f, goldAcc);
  drawLine(-88.0f, 10.5f, 86.0f, 10.5f, 1.2f, hullLine);

  /* ---- CABIN DECK 2 (upper bridge/lounge — TOP DECK) ---- */
  float cab2[] = {-62.0f, 40.0f, 64.0f, 40.0f, 54.0f, 68.0f, -54.0f, 68.0f};
  drawPolygon(cab2, 4, cabinWhite);
  float cab2Shd[] = {-62.0f, 40.0f, -54.0f, 68.0f, -62.0f, 68.0f};
  drawPolygon(cab2Shd, 3, cabinShd);
  /* deck 2 lounge windows (port side) */
  for (int i = 0; i < 4; ++i) {
    float wx = -50.0f + (float)i * 19.5f;
    drawRoundedPanel(wx, 47.5f, 14.5f, 12.5f, 2.5f,
                     makeColor(0.10f, 0.16f, 0.20f, 1.0f));
    drawRoundedPanel(wx + 1.2f, 48.8f, 12.0f, 10.2f, 2.0f, glassC);
  }
  /* captain's bridge front windows */
  drawRoundedPanel(30.0f, 47.0f, 24.0f, 15.5f, 3.0f,
                   makeColor(0.08f, 0.14f, 0.18f, 1.0f));
  drawRoundedPanel(31.5f, 48.2f, 21.0f, 13.0f, 2.5f, glassC);
  /* gold accent stripe */
  drawLine(-62.0f, 43.5f, 64.0f, 43.5f, 2.5f, goldAcc);
  drawLine(-62.0f, 40.5f, 64.0f, 40.5f, 1.2f, hullLine);
  /* chrome railing on top of deck 2 */
  drawLine(-54.0f, 68.0f, 54.0f, 68.0f, 2.2f, chrome);
  for (int i = 0; i < 13; ++i) {
    float px = -52.0f + (float)i * 8.3f;
    drawLine(px, 59.5f, px, 68.0f, 1.0f, chrome);
  }
  /* nav lights on upper deck corners */
  drawFilledCircle(-54.0f, 64.0f, 2.5f, makeColor(0.92f, 0.18f, 0.18f, 0.92f),
                   10); /* port red  */
  drawFilledCircle(54.0f, 64.0f, 2.5f, makeColor(0.24f, 0.88f, 0.28f, 0.92f),
                   10); /* stbd green */

  /* ---- OPEN SUNDECK (flat teak top of deck 2) ---- */
  float sunDeck[] = {-30.0f, 68.0f, 36.0f, 68.0f, 30.0f, 76.0f, -24.0f, 76.0f};
  drawPolygon(sunDeck, 4, deckTeak);
  for (int p = 0; p < 5; ++p) {
    float dly = -28.0f + (float)p * 13.0f;
    drawLine(dly, 68.5f, dly, 75.5f, 0.9f, deckDark);
  }
  /* tiny deck loungers */
  drawQuad(-22.0f, 69.5f, -14.0f, 71.5f, makeColor(0.96f, 0.72f, 0.22f, 1.0f));
  drawQuad(-10.0f, 69.5f, -2.0f, 71.5f, makeColor(0.22f, 0.72f, 0.90f, 1.0f));
  drawQuad(4.0f, 69.5f, 12.0f, 71.5f, makeColor(0.90f, 0.22f, 0.22f, 1.0f));

  /* ---- RADAR MAST (on top of deck 2) ---- */
  drawLine(6.0f, 76.0f, 6.0f, 96.0f, 2.2f,
           makeColor(0.22f, 0.26f, 0.28f, 1.0f));
  drawFilledEllipse(6.0f, 97.5f, 11.0f, 3.2f,
                    makeColor(0.30f, 0.34f, 0.38f, 1.0f), 18);
  drawLine(-8.0f, 97.0f, 20.0f, 97.0f, 1.2f,
           makeColor(0.36f, 0.40f, 0.44f, 1.0f));
  /* comm antenna */
  drawLine(16.0f, 95.0f, 16.0f, 108.0f, 1.4f,
           makeColor(0.20f, 0.22f, 0.24f, 1.0f));
  drawLine(12.5f, 106.5f, 19.5f, 101.0f, 0.9f,
           makeColor(0.26f, 0.30f, 0.32f, 1.0f));
  /* flag */
  drawLine(-12.0f, 76.0f, -12.0f, 96.0f, 1.6f,
           makeColor(0.20f, 0.24f, 0.26f, 1.0f));
  drawTriangle(-12.0f, 96.0f, -12.0f, 88.0f, 5.0f, 92.0f, flagRed);
  /* masthead light */
  drawFilledCircle(6.0f, 99.0f, 2.0f,
                   makeColor(1.0f, 0.96f, 0.72f, 0.65f + night * 0.35f), 10);
  if (night > 0.10f) {
    drawFilledCircle(6.0f, 99.0f, 7.5f,
                     makeColor(1.0f, 0.92f, 0.58f, night * 0.13f), 16);
  }

  /* ---- STERN SWIM PLATFORM ---- */
  drawQuad(-158.0f, -4.0f, -128.0f, 0.0f, deckTeak);
  drawLine(-158.0f, -4.0f, -128.0f, -4.0f, 1.0f, deckDark);
  drawLine(-158.0f, 0.0f, -158.0f, -4.0f, 2.0f, chrome);
  /* stern wake lines */
  drawLine(-158.0f, -24.0f, -200.0f, -28.0f, 2.0f,
           makeColor(0.90f, 0.97f, 0.99f, 0.35f));
  drawLine(-148.0f, -14.0f, -188.0f, -10.0f, 1.4f,
           makeColor(0.90f, 0.97f, 0.99f, 0.22f));

  glPopMatrix();
}

void drawSpeedBoat(float x, float y, float scale, int dir, float phase) {
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glRotatef(fastSin(phase) * (1.2f + stormIntensity * 3.8f), 0.0f, 0.0f, 1.0f);
  glScalef((float)dir * scale, scale, 1.0f);

  /* sporty modern yacht */
  float hull[] = {-58.0f, 0.0f, 66.0f, 0.0f, 39.0f, -18.0f, -40.0f, -18.0f};
  drawPolygon(hull, 4, makeColor(0.96f, 0.96f, 0.93f, 1.0f));
  drawQuad(-50.0f, -7.0f, 55.0f, -3.0f, makeColor(0.90f, 0.22f, 0.17f, 1.0f));
  drawQuad(-38.0f, -17.0f, 35.0f, -14.0f, makeColor(0.11f, 0.32f, 0.46f, 1.0f));

  float cabin[] = {-19.0f, 1.0f, 35.0f, 1.0f, 19.0f, 24.0f, -7.0f, 24.0f};
  drawPolygon(cabin, 4, makeColor(0.91f, 0.93f, 0.92f, 1.0f));
  float windshield[] = {-8.0f, 5.0f, 28.0f, 5.0f, 16.0f, 20.0f, -1.0f, 20.0f};
  drawPolygon(windshield, 4, makeColor(0.12f, 0.38f, 0.55f, 0.96f));
  drawLine(-18.0f, 25.0f, 31.0f, 25.0f, 2.2f,
           makeColor(0.20f, 0.24f, 0.28f, 1.0f));
  drawLine(7.0f, 25.0f, 7.0f, 36.0f, 1.5f,
           makeColor(0.20f, 0.24f, 0.28f, 1.0f));
  drawFilledEllipse(7.0f, 37.0f, 7.0f, 2.3f,
                    makeColor(0.66f, 0.69f, 0.71f, 1.0f), 14);
  drawFilledCircle(-28.0f, -7.0f, 3.5f, makeColor(0.18f, 0.27f, 0.31f, 1.0f),
                   14);
  drawFilledCircle(-14.0f, -7.0f, 3.5f, makeColor(0.18f, 0.27f, 0.31f, 1.0f),
                   14);

  drawLine(-58.0f, -20.0f, -105.0f, -24.0f, 2.8f,
           makeColor(0.90f, 0.97f, 0.98f, 0.70f));
  drawLine(-48.0f, -10.0f, -86.0f, -5.0f, 1.8f,
           makeColor(0.90f, 0.97f, 0.98f, 0.50f));
  glPopMatrix();
}

void drawRescueBoat(float x, float y, float scale, int dir, float phase) {
  glPushMatrix();
  glTranslatef(x, y, 0.0f);
  glRotatef(fastSin(phase) * (1.0f + stormIntensity * 4.2f), 0.0f, 0.0f, 1.0f);
  glScalef((float)dir * scale, scale, 1.0f);

  float hull[] = {-60.0f, 0.0f, 68.0f, 0.0f, 40.0f, -18.0f, -42.0f, -18.0f};
  drawPolygon(hull, 4, makeColor(0.95f, 0.96f, 0.94f, 1.0f));
  drawQuad(-52.0f, -7.5f, 56.0f, -3.0f, makeColor(0.88f, 0.18f, 0.16f, 1.0f));
  drawQuad(-39.0f, -17.0f, 36.0f, -14.0f, makeColor(0.10f, 0.28f, 0.41f, 1.0f));

  float cabin[] = {-17.0f, 1.0f, 34.0f, 1.0f, 20.0f, 24.0f, -4.0f, 24.0f};
  drawPolygon(cabin, 4, makeColor(0.93f, 0.95f, 0.94f, 1.0f));
  float windshield[] = {-7.0f, 5.0f, 27.0f, 5.0f, 16.0f, 20.0f, 0.0f, 20.0f};
  drawPolygon(windshield, 4, makeColor(0.12f, 0.40f, 0.58f, 0.96f));
  drawLine(-15.0f, 25.0f, 31.0f, 25.0f, 2.0f,
           makeColor(0.18f, 0.22f, 0.26f, 1.0f));
  drawLine(8.0f, 25.0f, 8.0f, 38.0f, 1.6f,
           makeColor(0.18f, 0.22f, 0.26f, 1.0f));
  drawFilledEllipse(8.0f, 39.0f, 7.0f, 2.4f,
                    makeColor(0.72f, 0.75f, 0.78f, 1.0f), 14);

  drawFilledCircle(50.0f, 12.0f, 3.2f, makeColor(1.0f, 0.82f, 0.30f, 0.92f),
                   14);
  drawLine(-60.0f, -20.0f, -105.0f, -24.0f, 2.8f,
           makeColor(0.90f, 0.97f, 0.98f, 0.72f));
  drawLine(-48.0f, -10.0f, -86.0f, -5.0f, 1.8f,
           makeColor(0.90f, 0.97f, 0.98f, 0.52f));
  glPopMatrix();

  /* keep the label directly beneath the emergency boat */
  float tx = x - 30.0f * scale;
  float ty = y - 28.0f * scale;
  drawText(tx, ty, GLUT_BITMAP_HELVETICA_10, "Rescue Boat",
           makeColor(0.88f, 0.12f, 0.12f, 0.95f));
}

void drawBoats() {
  if (!boatsEnabled)
    return;
  float topY = waterSurfaceY();

  /* near-shore sailboats go closer to the beach side */
  for (int i = 0; i < ACTIVE_BOATS; ++i) {
    float x = boats[i].x;
    float sc = boats[i].scale * 1.12f;
    if (boats[i].type == 0) {
      drawSailBoat(
          x, topY - 62.0f + fastSin(boats[i].phase) * 2.0f + surgeLevel * 8.0f,
          sc * 1.00f, boats[i].direction, boats[i].phase);
    } else if (boats[i].type == 1) {
      drawFishingBoat(
          x, topY - 86.0f + fastSin(boats[i].phase) * 1.5f + surgeLevel * 10.0f,
          sc * 1.06f, boats[i].direction, boats[i].phase);
    } else if (boats[i].type == 2) {
      // Small version of the luxury ship removed as requested
    } else {
      drawSpeedBoat(
          x, topY - 74.0f + fastSin(boats[i].phase) * 1.5f + surgeLevel * 9.0f,
          sc * 1.12f, boats[i].direction, boats[i].phase);
    }
  }

  /* deeper-lane passenger ships: larger and layered for better composition */
  if (horizonShipX[1] > 110.0f && horizonShipX[1] < WORLD_W + 140.0f)
    drawSpeedBoat(horizonShipX[1], 98.0f + surgeLevel * 18.0f, 1.36f, -1,
                  globalTime * 0.24f + 1.7f);
  if (horizonShipX[0] > 145.0f && horizonShipX[0] < WORLD_W + 170.0f)
    drawCargoShip(horizonShipX[0], 56.0f + surgeLevel * 24.0f, 1.10f, 1,
                  globalTime * 0.26f);

  if (surgeLevel > 0.18f) {
    drawRescueBoat(220.0f + fastSin(globalTime * 0.7f) * 18.0f, topY - 80.0f,
                   1.24f, 1, globalTime * 1.4f);
    drawRescueBoat(1360.0f + fastSin(globalTime * 0.8f + 2.0f) * 16.0f,
                   topY - 84.0f, 1.18f, -1, globalTime * 1.6f);
  }
}

/* ============================================================
   SEA LIFE

   ============================================================ */
void drawSeaLife() {
  if (rainIntensity > 0.12f || surgeLevel > 0.14f)
    return;
  float topY = waterSurfaceY();
  drawSwimmer(470.0f, minimumValue(topY - 42.0f, 183.0f), 0.75f,
              globalTime * 3.0f, makeColor(0.94f, 0.32f, 0.20f, 1.0f));
  drawSwimmer(905.0f, minimumValue(topY - 55.0f, 168.0f), 0.68f,
              globalTime * 2.5f + 2.0f, makeColor(0.16f, 0.58f, 0.76f, 1.0f));
  drawSwimmer(1040.0f, minimumValue(topY - 38.0f, 188.0f), 0.62f,
              globalTime * 2.8f + 4.0f, makeColor(0.95f, 0.76f, 0.22f, 1.0f));
  float shore = topY - 18.0f;
  drawShallowWalker(710.0f, shore, 0.72f, globalTime * 1.6f,
                    makeColor(0.97f, 0.66f, 0.20f, 1.0f));
  drawShallowWalker(820.0f, shore - 2.0f, 0.68f, globalTime * 1.7f + 1.0f,
                    makeColor(0.18f, 0.70f, 0.40f, 1.0f));
  drawShallowWalker(1180.0f, shore - 1.0f, 0.70f, globalTime * 1.5f + 2.4f,
                    makeColor(0.92f, 0.46f, 0.36f, 1.0f));
  drawShallowWalker(1280.0f, shore + 1.0f, 0.66f, globalTime * 1.4f + 3.1f,
                    makeColor(0.28f, 0.62f, 0.96f, 1.0f));
  drawRainbowBall(980.0f, topY - 10.0f, 7.0f);
  drawRainbowBall(1095.0f, topY - 15.0f, 6.5f);
  /* distant fish silhouettes */
  for (int i = 0; i < 8; ++i) {
    float x = 80.0f + (float)i * 205.0f +
              fastSin(globalTime * 0.4f + (float)i) * 12.0f;
    float y = 42.0f + deterministicNoise(i + 311) * 70.0f;
    float alpha = 0.16f * (1.0f - stormIntensity * 0.5f);
    drawFilledEllipse(x, y, 18.0f, 4.0f, makeColor(0.04f, 0.15f, 0.18f, alpha),
                      18);
    drawTriangle(x + 12.0f, y, x + 26.0f, y + 8.0f, x + 26.0f, y - 8.0f,
                 makeColor(0.04f, 0.15f, 0.18f, alpha));
  }
}

/* ============================================================
   RAIN

   ============================================================ */
void drawRain() {
  if (rainIntensity < 0.02f)
    return;
  float slant = 7.0f + windStrength * 8.0f;
  Color rc = makeColor(0.84f, 0.92f, 0.99f, 0.16f + rainIntensity * 0.22f);
  glLineWidth(1.2f);
  useColor(rc);
  glBegin(GL_LINES);
  for (int i = 0; i < 190; ++i) {
    float sX = deterministicNoise(i * 5 + 101),
          sY = deterministicNoise(i * 5 + 102);
    float sp = 430.0f + deterministicNoise(i * 5 + 103) * 260.0f;
    float x = sX * (WORLD_W + 160.0f) - 80.0f,
          y = 900.0f - (sY * 920.0f + globalTime * sp);
    while (y < 0.0f)
      y += 930.0f;
    while (y > 930.0f)
      y -= 930.0f;
    float len = 11.0f + deterministicNoise(i * 5 + 104) * 13.0f;
    glVertex2f(x, y);
    glVertex2f(x - slant, y - len);
  }
  glEnd();

  Color rf = makeColor(0.74f, 0.86f, 0.95f, 0.10f + rainIntensity * 0.16f);
  glLineWidth(0.9f);
  useColor(rf);
  glBegin(GL_LINES);
  for (int i = 0; i < 110; ++i) {
    float sX = deterministicNoise(i * 5 + 601),
          sY = deterministicNoise(i * 5 + 602);
    float sp = 320.0f + deterministicNoise(i * 5 + 603) * 180.0f;
    float x = sX * (WORLD_W + 180.0f) - 90.0f,
          y = 900.0f - (sY * 910.0f + globalTime * sp);
    while (y < 0.0f)
      y += 920.0f;
    while (y > 920.0f)
      y -= 920.0f;
    float len = 8.0f + deterministicNoise(i * 5 + 604) * 8.0f;
    glVertex2f(x, y);
    glVertex2f(x - slant * 0.68f, y - len);
  }
  glEnd();

  for (int i = 0; i < 72; ++i) {
    float x = deterministicNoise(i * 7 + 420) * WORLD_W,
          y = 208.0f + deterministicNoise(i * 7 + 421) * 148.0f;
    float pulse = absoluteValue(fastSin(globalTime * 5.5f + (float)i));
    drawEllipseOutline(
        x, y, 4.0f + pulse * 8.0f, 1.2f + pulse * 2.2f, 1.0f,
        makeColor(0.72f, 0.88f, 0.96f, rainIntensity * (1.0f - pulse) * 0.44f),
        18);
  }
}

/* ============================================================
   ATMOSPHERE EFFECTS
   ============================================================ */
void drawStormMist() {
  float amt = stormIntensity * 0.28f + rainIntensity * 0.10f;
  if (amt < 0.01f)
    return;
  for (int i = 0; i < 9; ++i) {
    float y1 = 360.0f + (float)i * 45.0f, y2 = y1 + 75.0f;
    float sh = fastSin(globalTime * 0.15f + (float)i) * 55.0f;
    drawGradientQuad(-100.0f + sh, y1, WORLD_W + 100.0f + sh, y2,
                     makeColor(0.68f, 0.74f, 0.76f, amt * 0.03f),
                     makeColor(0.68f, 0.74f, 0.76f, amt * 0.09f));
  }
}

void drawWindDebris() {
  if (stormIntensity < 0.62f)
    return;
  Color leaf = makeColor(0.18f, 0.34f, 0.12f, stormIntensity * 0.80f);
  for (int i = 0; i < 10; ++i) {
    float sp = 120.0f + deterministicNoise(i + 800) * 160.0f;
    float x = deterministicNoise(i + 900) * WORLD_W + globalTime * sp;
    while (x > WORLD_W + 40.0f)
      x -= WORLD_W + 80.0f;
    float y = 250.0f + deterministicNoise(i + 1000) * 380.0f +
              fastSin(globalTime * 2.0f + (float)i) * 35.0f;
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glRotatef((globalTime * 5.0f + (float)i) * 57.2958f, 0.0f, 0.0f, 1.0f);
    drawFilledEllipse(0.0f, 0.0f, 6.0f, 2.5f, leaf, 14);
    glPopMatrix();
  }
}

void drawVignette() {
  float night = getNightAmount(),
        amt = 0.07f + night * 0.09f + stormIntensity * 0.10f;
  drawGradientQuad(0.0f, 0.0f, 80.0f, WORLD_H, makeColor(0.0f, 0.0f, 0.0f, amt),
                   makeColor(0.0f, 0.0f, 0.0f, 0.0f));
  glBegin(GL_QUADS);
  glColor4f(0.0f, 0.0f, 0.0f, 0.0f);
  glVertex2f(WORLD_W - 80.0f, 0.0f);
  glVertex2f(WORLD_W - 80.0f, WORLD_H);
  glColor4f(0.0f, 0.0f, 0.0f, amt);
  glVertex2f(WORLD_W, WORLD_H);
  glVertex2f(WORLD_W, 0.0f);
  glEnd();
  drawGradientQuad(0.0f, 0.0f, WORLD_W, 48.0f, makeColor(0.0f, 0.0f, 0.0f, amt),
                   makeColor(0.0f, 0.0f, 0.0f, 0.0f));
}

/* ============================================================
   HUD
   ============================================================ */
void drawStatusPill(float x, float y, const char *label, const char *value,
                    Color accent) {
  drawRoundedPanel(x, y, 188.0f, 34.0f, 8.0f,
                   makeColor(0.03f, 0.05f, 0.08f, 0.68f));
  drawQuad(x, y, x + 5.0f, y + 34.0f, accent);
  drawText(x + 13.0f, y + 20.0f, GLUT_BITMAP_HELVETICA_10, label,
           makeColor(0.74f, 0.80f, 0.84f, 0.95f));
  drawText(x + 105.0f, y + 20.0f, GLUT_BITMAP_HELVETICA_12, value,
           makeColor(0.96f, 0.98f, 1.0f, 1.0f));
}

void drawHUD() {
  if (!showHelp)
    return;
  drawRoundedPanel(22.0f, 706.0f, 390.0f, 168.0f, 15.0f,
                   makeColor(0.02f, 0.04f, 0.07f, 0.70f));
  drawText(43.0f, 842.0f, GLUT_BITMAP_HELVETICA_18, "COASTAL HORIZON",
           makeColor(0.96f, 0.98f, 1.0f, 1.0f));
  drawText(43.0f, 820.0f, GLUT_BITMAP_HELVETICA_12,
           "Living Marine Drive, Rain & Storm-Surge Simulation",
           makeColor(0.50f, 0.84f, 0.94f, 1.0f));
  drawLine(43.0f, 806.0f, 386.0f, 806.0f, 1.0f,
           makeColor(0.58f, 0.76f, 0.82f, 0.42f));

  drawText(43.0f, 783.0f, GLUT_BITMAP_HELVETICA_12, "D  Day",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(114.0f, 783.0f, GLUT_BITMAP_HELVETICA_12, "N  Night",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(206.0f, 783.0f, GLUT_BITMAP_HELVETICA_12, "A  Auto Cycle",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(282.0f, 783.0f, GLUT_BITMAP_HELVETICA_12, "R  Rain",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(43.0f, 760.0f, GLUT_BITMAP_HELVETICA_12, "T  Traffic",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(167.0f, 760.0f, GLUT_BITMAP_HELVETICA_12, "B  Boats",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(282.0f, 760.0f, GLUT_BITMAP_HELVETICA_12, "M  People",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(43.0f, 737.0f, GLUT_BITMAP_HELVETICA_12, "1 Red  2 Yellow",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(206.0f, 737.0f, GLUT_BITMAP_HELVETICA_12, "3 Green",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(282.0f, 737.0f, GLUT_BITMAP_HELVETICA_12, "P  Pause",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(43.0f, 714.0f, GLUT_BITMAP_HELVETICA_12, "H  Hide Panel",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(167.0f, 714.0f, GLUT_BITMAP_HELVETICA_12, "+ / -  Speed",
           makeColor(0.90f, 0.93f, 0.95f, 0.95f));
  drawText(282.0f, 714.0f, GLUT_BITMAP_HELVETICA_12, "Esc  Exit",
           makeColor(0.70f, 0.78f, 0.82f, 0.95f));

  Color wA = rainIntensity > 0.22f ? makeColor(0.30f, 0.72f, 0.98f, 1.0f)
                                   : makeColor(0.24f, 0.78f, 0.64f, 1.0f);
  Color lA = getDaylight() > 0.50f ? makeColor(1.0f, 0.76f, 0.25f, 1.0f)
                                   : makeColor(0.52f, 0.72f, 1.0f, 1.0f);
  const char *tt = "DAY";
  if (getDaylight() < 0.30f)
    tt = "NIGHT";
  else if (getSunsetAmount() > 0.45f)
    tt = "GOLDEN HOUR";
  drawStatusPill(1390.0f, 831.0f, "TIME", tt, lA);
  drawStatusPill(1390.0f, 790.0f, "WEATHER",
                 rainIntensity > 0.22f ? "RAIN" : "CLEAR", wA);
}

void drawOpeningTitle() {
  if (!showTitle)
    return;
  float fade = 1.0f;
  if (titleFrames > 130)
    fade = clampValue(1.0f - (float)(titleFrames - 130) / 90.0f, 0.0f, 1.0f);
  /* Background box removed so it looks like a floating alert */
  float lW = 280.0f + fastSin(globalTime * 1.5f) * 60.0f;
  drawLine(800.0f - lW * 0.5f, 508.0f, 800.0f + lW * 0.5f, 508.0f, 1.5f,
           makeColor(0.42f, 0.84f, 0.96f, fade * 0.55f));
  drawCenteredText(800.0f, 490.0f, GLUT_BITMAP_TIMES_ROMAN_24,
                   "COASTAL HORIZON", 14.0f,
                   makeColor(0.96f, 0.98f, 1.0f, fade));
  drawCenteredText(800.0f, 455.0f, GLUT_BITMAP_HELVETICA_18,
                   "A Living Marine Drive & Dynamic Rain Simulation", 9.0f,
                   makeColor(0.44f, 0.84f, 0.96f, fade));
  drawLine(545.0f, 430.0f, 1055.0f, 430.0f, 1.0f,
           makeColor(0.54f, 0.78f, 0.86f, fade * 0.55f));
  drawCenteredText(800.0f, 398.0f, GLUT_BITMAP_HELVETICA_12,
                   "Built entirely with OpenGL primitives and GLUT animation",
                   7.0f, makeColor(0.83f, 0.87f, 0.90f, fade));
  drawCenteredText(800.0f, 370.0f, GLUT_BITMAP_HELVETICA_12,
                   "Press any key to explore", 7.0f,
                   makeColor(1.0f, 0.80f, 0.34f, fade));
}

/* ============================================================
   INITIALIZATION
   ============================================================ */
void initializeObjects() {
  clouds[0] = {120.0f, 760.0f, 0.72f, 10.0f, 0.78f};
  clouds[1] = {430.0f, 690.0f, 0.52f, 15.0f, 0.62f};
  clouds[2] = {780.0f, 790.0f, 0.88f, 8.0f, 0.86f};
  clouds[3] = {1180.0f, 720.0f, 0.65f, 12.0f, 0.72f};
  clouds[4] = {1500.0f, 810.0f, 0.50f, 17.0f, 0.58f};
  clouds[5] = {980.0f, 635.0f, 0.38f, 21.0f, 0.46f};
  clouds[6] = {250.0f, 625.0f, 0.42f, 19.0f, 0.50f};

  for (int i = 0; i < ACTIVE_BIRDS; ++i) {
    birds[i].x = 70.0f + deterministicNoise(i * 7 + 1) * 1460.0f;
    birds[i].y = 610.0f + deterministicNoise(i * 7 + 2) * 230.0f;
    birds[i].scale = 0.45f + deterministicNoise(i * 7 + 3) * 0.55f;
    birds[i].speed = 17.0f + deterministicNoise(i * 7 + 4) * 28.0f;
    birds[i].phase = deterministicNoise(i * 7 + 5) * TWO_PI_F;
    birds[i].direction = (i % 4 == 0) ? -1 : 1;
  }

  /* right-lane vehicles (direction=+1): spaced by actual vehicle half-widths +
   * gap */
  vehicles[0] = {-240.0f, 377.0f, 0.76f, 92.0f, 1,
                 6,       1.0f,   1.0f,  1.0f}; /* police car */
  vehicles[1] = {-100.0f, 377.0f, 0.72f, 78.0f, 1,
                 4,       0.18f,  0.54f, 0.78f}; /* blue hatchback */
  vehicles[2] = {90.0f, 377.0f, 0.70f, 84.0f, 1,
                 2,     0.28f,  0.50f, 0.24f}; /* green SUV      */
  vehicles[3] = {340.0f, 377.0f, 0.68f, 96.0f, 1,
                 0,      0.94f,  0.72f, 0.12f}; /* yellow sedan   */
  vehicles[4] = {570.0f, 377.0f, 0.80f, 75.0f, 1,
                 1,      0.96f,  0.78f, 0.18f}; /* yellow bus     */
  vehicles[5] = {900.0f, 377.0f, 0.66f, 88.0f, 1,
                 7,      1.0f,   1.0f,  1.0f}; /* ambulance      */
  /* left-lane vehicles (direction=-1): spaced from right side */
  vehicles[6] = {1550.0f, 410.0f, 0.66f, 80.0f, -1,
                 0,       0.92f,  0.92f, 0.88f}; /* silver sedan   */
  vehicles[7] = {1350.0f, 410.0f, 0.72f, 89.0f, -1,
                 6,       1.0f,   1.0f,  1.0f}; /* police car     */
  vehicles[8] = {1080.0f, 410.0f, 0.69f, 74.0f, -1,
                 5,       0.28f,  0.68f, 0.66f}; /* teal coach bus */
  vehicles[9] = {820.0f, 410.0f, 0.65f, 94.0f, -1,
                 7,      1.0f,   1.0f,  1.0f}; /* ambulance      */
  for (int i = 0; i < ACTIVE_VEHICLES; ++i) {
    vehicleWheelRot[i] = 0.0f;
    vehicleActualMove[i] = 0.0f;
  }

  for (int i = 0; i < ACTIVE_PEOPLE; ++i) {
    people[i].x = 110.0f + deterministicNoise(i * 9 + 1) * 1380.0f;
    people[i].layer = (i < 8) ? 0 : ((i < 14) ? 1 : 2);
    people[i].y = 321.0f;
    people[i].scale = (people[i].layer == 0)
                          ? (0.58f + deterministicNoise(i * 9 + 2) * 0.15f)
                          : (0.70f + deterministicNoise(i * 9 + 2) * 0.18f);
    people[i].speed = 18.0f + deterministicNoise(i * 9 + 3) * 27.0f;
    people[i].phase = deterministicNoise(i * 9 + 4) * TWO_PI_F;
    people[i].direction = (i % 3 == 0) ? -1 : 1;
    people[i].style = i % 4;
    people[i].shirtR = 0.18f + deterministicNoise(i * 9 + 5) * 0.72f;
    people[i].shirtG = 0.18f + deterministicNoise(i * 9 + 6) * 0.66f;
    people[i].shirtB = 0.18f + deterministicNoise(i * 9 + 7) * 0.68f;
  }

  boats[0] = {620.0f, 150.0f, 0.78f, 24.0f, 0.4f, 1, 0};
  boats[1] = {760.0f, 112.0f, 0.88f, 18.0f, 1.2f, 1, 1};
  boats[2] = {1040.0f, 136.0f, 0.52f, 9.0f, 2.4f, -1, 2};
  boats[3] = {1370.0f, 94.0f, 0.72f, 36.0f, 3.3f, -1, 3};
  boats[4] = {1570.0f, 174.0f, 0.62f, 20.0f, 4.4f, -1, 0};
}

/* ============================================================
   SCENE UPDATE
   ============================================================ */
void updateClouds(float dt) {
  float sf = 1.0f + stormIntensity * 2.8f;
  for (int i = 0; i < ACTIVE_CLOUDS; ++i) {
    clouds[i].x += clouds[i].speed * sf * dt;
    if (clouds[i].x > WORLD_W + 170.0f) {
      clouds[i].x = -190.0f;
      clouds[i].y = 620.0f + deterministicNoise(i + titleFrames) * 205.0f;
    }
  }
}

void updateBirds(float dt) {
  for (int i = 0; i < ACTIVE_BIRDS; ++i) {
    birds[i].x += (float)birds[i].direction * birds[i].speed *
                  (1.0f + rainIntensity * 0.25f) * dt;
    birds[i].phase += dt * (4.0f + stormIntensity * 3.0f);
    if (birds[i].direction > 0 && birds[i].x > WORLD_W + 70.0f) {
      birds[i].x = -70.0f;
      birds[i].y = 610.0f + deterministicNoise(i + titleFrames * 2) * 220.0f;
    } else if (birds[i].direction < 0 && birds[i].x < -70.0f) {
      birds[i].x = WORLD_W + 70.0f;
      birds[i].y = 610.0f + deterministicNoise(i + titleFrames * 3) * 220.0f;
    }
  }
}

float vehicleQueueGap(const Vehicle &v) {
  float base = 78.0f;
  if (v.type == 1 || v.type == 5)
    base = 108.0f;
  else if (v.type == 2 || v.type == 3)
    base = 90.0f;
  return base * v.scale + 16.0f;
}

float vehicleWheelRadius(const Vehicle &v) {
  float r = 11.0f;
  if (v.type == 1)
    r = 12.0f;
  else if (v.type == 2 || v.type == 6)
    r = 11.8f;
  else if (v.type == 5)
    r = 11.8f;
  else if (v.type == 7)
    r = 11.5f;
  return r * v.scale;
}

float vehicleHalfLength(const Vehicle &v) {
  float halfLen = 46.0f;
  if (v.type == 1)
    halfLen = 58.0f;
  else if (v.type == 2 || v.type == 6)
    halfLen = 45.0f;
  else if (v.type == 4)
    halfLen = 44.0f;
  else if (v.type == 5)
    halfLen = 68.0f;
  else if (v.type == 3)
    halfLen = 50.0f;
  else if (v.type == 7)
    halfLen = 55.0f;
  return halfLen * v.scale;
}

void updateTrafficSignal(float dt) {
  if (!trafficEnabled)
    return;
  if (!trafficManualControl) {
    trafficSignalTimer += dt;
    while (trafficSignalTimer >= 14.0f)
      trafficSignalTimer -= 14.0f;
    if (trafficSignalTimer < 7.0f)
      trafficSignalState = 0;
    else if (trafficSignalTimer < 9.0f)
      trafficSignalState = 1;
    else
      trafficSignalState = 2;
  }
}

void updateVehicles(float dt) {
  if (!trafficEnabled)
    return;
  float ws = maximumValue(1.0f - rainIntensity * 0.16f, 0.55f);
  float speedMul = 1.0f;
  if (trafficSignalState == 1)
    speedMul = 0.35f;

  const float stopRightLine = 744.0f;
  const float stopLeftLine = 856.0f;
  const float queueRange = 650.0f;
  float proposed[ACTIVE_VEHICLES];

  for (int i = 0; i < ACTIVE_VEHICLES; ++i) {
    float move =
        (float)vehicles[i].direction * vehicles[i].speed * ws * speedMul * dt;
    proposed[i] = vehicles[i].x + move;
  }

  if (trafficSignalState == 2 || trafficSignalState == 1) {
    int orderR[ACTIVE_VEHICLES], countR = 0;
    for (int i = 0; i < ACTIVE_VEHICLES; ++i)
      if (vehicles[i].direction > 0)
        orderR[countR++] = i;
    for (int a = 0; a < countR - 1; ++a)
      for (int b = a + 1; b < countR; ++b)
        if (vehicles[orderR[a]].x < vehicles[orderR[b]].x) {
          int t = orderR[a];
          orderR[a] = orderR[b];
          orderR[b] = t;
        }

    float nextCenter = stopRightLine;
    for (int k = 0; k < countR; ++k) {
      int i = orderR[k];
      float halfLen = vehicleHalfLength(vehicles[i]);
      float stopCenter = nextCenter - halfLen;
      if (vehicles[i].x < stopRightLine &&
          vehicles[i].x > stopRightLine - queueRange) {
        if (proposed[i] > stopCenter)
          proposed[i] = stopCenter;
        nextCenter = proposed[i] - halfLen - 18.0f;
      }
    }

    int orderL[ACTIVE_VEHICLES], countL = 0;
    for (int i = 0; i < ACTIVE_VEHICLES; ++i)
      if (vehicles[i].direction < 0)
        orderL[countL++] = i;
    for (int a = 0; a < countL - 1; ++a)
      for (int b = a + 1; b < countL; ++b)
        if (vehicles[orderL[a]].x > vehicles[orderL[b]].x) {
          int t = orderL[a];
          orderL[a] = orderL[b];
          orderL[b] = t;
        }

    nextCenter = stopLeftLine;
    for (int k = 0; k < countL; ++k) {
      int i = orderL[k];
      float halfLen = vehicleHalfLength(vehicles[i]);
      float stopCenter = nextCenter + halfLen;
      if (vehicles[i].x > stopLeftLine &&
          vehicles[i].x < stopLeftLine + queueRange) {
        if (proposed[i] < stopCenter)
          proposed[i] = stopCenter;
        nextCenter = proposed[i] + halfLen + 18.0f;
      }
    }
  }

  for (int i = 0; i < ACTIVE_VEHICLES; ++i) {
    float oldX = vehicles[i].x;
    vehicles[i].x = proposed[i];
    vehicleActualMove[i] = vehicles[i].x - oldX;
    if (absoluteValue(vehicleActualMove[i]) < 0.0005f)
      vehicleActualMove[i] = 0.0f;
    float wheelR = maximumValue(vehicleWheelRadius(vehicles[i]), 4.0f);
    if (absoluteValue(vehicleActualMove[i]) > 0.0f)
      vehicleWheelRot[i] -= vehicleActualMove[i] / wheelR;

    if (vehicles[i].direction > 0 && vehicles[i].x > WORLD_W + 170.0f) {
      vehicles[i].x = -180.0f;
      vehicleWheelRot[i] = 0.0f;
    } else if (vehicles[i].direction < 0 && vehicles[i].x < -170.0f) {
      vehicles[i].x = WORLD_W + 180.0f;
      vehicleWheelRot[i] = 0.0f;
    }
  }
}

void updatePeople(float dt) {
  if (!peopleEnabled)
    return;
  float pace = (rainIntensity > 0.18f) ? 0.45f : 1.0f;
  for (int i = 0; i < ACTIVE_PEOPLE; ++i) {
    people[i].x += (float)people[i].direction * people[i].speed * pace * dt;
    people[i].phase += dt * people[i].speed * 0.15f * pace;
    if (people[i].direction > 0 && people[i].x > WORLD_W + 50.0f)
      people[i].x = -50.0f;
    else if (people[i].direction < 0 && people[i].x < -50.0f)
      people[i].x = WORLD_W + 50.0f;
  }
}

void updateBoats(float dt) {
  if (!boatsEnabled)
    return;
  float sf = 1.0f + rainIntensity * 0.12f;
  for (int i = 0; i < ACTIVE_BOATS; ++i) {
    boats[i].x += (float)boats[i].direction * boats[i].speed * sf * dt;
    boats[i].phase += dt * 1.2f;
    if (boats[i].direction > 0 && boats[i].x > WORLD_W + 180.0f)
      boats[i].x = -190.0f;
    else if (boats[i].direction < 0 && boats[i].x < -190.0f)
      boats[i].x = WORLD_W + 190.0f;
  }
  for (int i = 0; i < 3; ++i) {
    horizonShipX[i] += horizonShipSpeed[i] * dt;
    if (horizonShipSpeed[i] > 0.0f && horizonShipX[i] > WORLD_W + 240.0f)
      horizonShipX[i] = -240.0f;
    if (horizonShipSpeed[i] < 0.0f && horizonShipX[i] < -240.0f)
      horizonShipX[i] = WORLD_W + 240.0f;
  }
}

void updateWeather(float dt) {
  rainIntensity = approachValue(rainIntensity, targetRainIntensity, dt * 0.26f);
  targetStormIntensity = rainIntensity * 0.55f;
  targetSurgeLevel = smoothStep(0.42f, 0.72f, rainIntensity) * 0.95f;
  stormIntensity =
      approachValue(stormIntensity, targetStormIntensity, dt * 0.18f);
  surgeLevel = approachValue(surgeLevel, targetSurgeLevel, dt * 0.12f);
  windStrength = 0.22f + stormIntensity * 0.40f + rainIntensity * 0.18f;
  windPhase += dt * (1.0f + windStrength * 1.0f);
  wavePhase += dt * (1.15f + stormIntensity * 0.85f + surgeLevel * 0.25f);
  towerBladeAngle += dt * (1.18f + windStrength * 1.48f);
  while (towerBladeAngle > TWO_PI_F)
    towerBladeAngle -= TWO_PI_F;
  wheelAngle -= dt * (3.0f + animationSpeed * 2.0f);

  cameraShake = 0.0f;
  if (rainIntensity > 0.58f && stormIntensity > 0.28f) {
    lightningTimer -= dt;
    lightningFlash = maximumValue(0.0f, lightningFlash - dt * 4.8f);
    if (lightningTimer <= 0.0f) {
      lightningFlash = 1.0f;
      float seed = deterministicNoise((int)(globalTime * 100.0f) + 77);
      lightningTimer = 1.8f + seed * 3.4f;
    }
  } else {
    lightningFlash = maximumValue(0.0f, lightningFlash - dt * 4.0f);
    lightningTimer = 1.8f;
  }
}

void updateDayNight(float dt) {
  if (autoDayNight) {
    dayPhase += dt * 0.012f * animationSpeed;
    if (dayPhase >= 1.0f)
      dayPhase -= 1.0f;
    targetDayPhase = dayPhase;
  } else {
    float diff = targetDayPhase - dayPhase;
    if (diff > 0.5f)
      diff -= 1.0f;
    else if (diff < -0.5f)
      diff += 1.0f;
    dayPhase += diff * dt * 0.65f;
    if (dayPhase < 0.0f)
      dayPhase += 1.0f;
    if (dayPhase >= 1.0f)
      dayPhase -= 1.0f;
  }
}

void updateScene(float dt) {
  if (isPaused)
    return;
  dt *= animationSpeed;
  globalTime += dt;
  starTwinkle += dt * 2.0f;
  updateDayNight(dt);
  updateWeather(dt);
  updateClouds(dt);
  updateBirds(dt);
  updateTrafficSignal(dt);
  updateVehicles(dt);
  updatePeople(dt);
  updateBoats(dt);
}

/* ============================================================
   DISPLAY CALLBACK
   ============================================================ */
void display() {
  glClear(GL_COLOR_BUFFER_BIT);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  drawSkyGradient();
  drawStars();
  drawSunAndMoon();
  drawClouds();
  drawBirds();
  drawCitySkyline();
  drawPromenadeAndRoad();
  drawVehicles();
  drawPromenadeForegroundObjects();
  drawTrafficSignalForeground();
  drawForegroundRoadPalms();
  drawStormBarrier();
  drawBeachGradient();
  drawBeachDetails();
  drawWaterBody();
  drawSeaLife();
  drawPeople();
  drawPalmTree(640.0f, 236.0f, 0.95f, -8.0f, 1);
  /* beach-edge palms in the absolute foreground so nearby people pass behind
   * them */
  drawPalmTree(75.0f, 216.0f, 1.06f, 15.0f, 1);
  drawPalmTree(1540.0f, 216.0f, 1.12f, -18.0f, 1);
  drawForegroundFloodOverlay();
  /* keep boats and ships in the very front of the coastal scene */
  drawBoats();
  drawRain();
  drawStormMist();
  drawWindDebris();
  drawLightning();
  drawVignette();
  glLoadIdentity();
  drawHUD();
  drawOpeningTitle();
  glutSwapBuffers();
}

/* ============================================================
   RESHAPE / INPUT / TIMER
   ============================================================ */
void reshape(int width, int height) {
  windowWidth = width;
  windowHeight = height;
  if (height == 0)
    height = 1;
  float tA = WORLD_W / WORLD_H, aA = (float)width / (float)height;
  if (aA > tA) {
    int vW = (int)((float)height * tA);
    glViewport((width - vW) / 2, 0, vW, height);
  } else {
    int vH = (int)((float)width / tA);
    glViewport(0, (height - vH) / 2, width, vH);
  }
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0.0f, WORLD_W, 0.0f, WORLD_H, -1.0f, 1.0f);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
}

void setDayMode() {
  autoDayNight = 0;
  targetDayPhase = 0.48f;
}
void setNightMode() {
  autoDayNight = 0;
  targetDayPhase = 0.00f;
}
void toggleDayNight() {
  if (getDaylight() > 0.45f)
    setNightMode();
  else
    setDayMode();
}
void toggleRain() {
  rainMode = !rainMode;
  if (rainMode)
    targetRainIntensity = 0.66f;
  else
    targetRainIntensity = 0.0f;
}

void keyboard(unsigned char key, int, int) {
  if (showTitle) {
    showTitle = 0;
    titleFrames = 999;
    glutPostRedisplay();
    return;
  }
  if (key == 27) {
    exit(0);
    return;
  }
  if (key == 'd' || key == 'D')
    setDayMode();
  else if (key == 'n' || key == 'N')
    setNightMode();
  else if (key == 'a' || key == 'A')
    autoDayNight = !autoDayNight;
  else if (key == 'r' || key == 'R')
    toggleRain();
  else if (key == 'p' || key == 'P' || key == ' ')
    isPaused = !isPaused;
  else if (key == 't' || key == 'T')
    trafficEnabled = !trafficEnabled;
  else if (key == 'b' || key == 'B')
    boatsEnabled = !boatsEnabled;
  else if (key == 'm' || key == 'M')
    peopleEnabled = !peopleEnabled;
  else if (key == 'h' || key == 'H')
    showHelp = !showHelp;
  else if (key == '1') {
    trafficSignalState = 2;
    trafficManualControl = 1;
  } else if (key == '2') {
    trafficSignalState = 1;
    trafficManualControl = 1;
  } else if (key == '3') {
    trafficSignalState = 0;
    trafficManualControl = 1;
  } else if (key == '+' || key == '=')
    animationSpeed = minimumValue(3.0f, animationSpeed + 0.15f);
  else if (key == '-' || key == '_')
    animationSpeed = maximumValue(0.25f, animationSpeed - 0.15f);
  else if (key == '0') {
    animationSpeed = 1.0f;
    manualVehicleShift = 0.0f;
  }
  glutPostRedisplay();
}

void specialKeys(int key, int, int) {
  if (key == GLUT_KEY_LEFT)
    manualVehicleShift -= 18.0f;
  else if (key == GLUT_KEY_RIGHT)
    manualVehicleShift += 18.0f;
  else if (key == GLUT_KEY_UP)
    animationSpeed = minimumValue(3.0f, animationSpeed + 0.10f);
  else if (key == GLUT_KEY_DOWN)
    animationSpeed = maximumValue(0.25f, animationSpeed - 0.10f);
  glutPostRedisplay();
}

void timer(int) {
  if (showTitle) {
    ++titleFrames;
    if (titleFrames > 220)
      showTitle = 0;
  }
  updateScene(0.016f);
  glutPostRedisplay();
  glutTimerFunc(16, timer, 0);
}

/* ============================================================
   OPENGL INIT + MAIN
   ============================================================ */
void initializeOpenGL() {
  glClearColor(0.02f, 0.04f, 0.07f, 1.0f);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_LINE_SMOOTH);
  glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
  glDisable(GL_DEPTH_TEST);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0.0f, WORLD_W, 0.0f, WORLD_H, -1.0f, 1.0f);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
}

int main(int argc, char **argv) {
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
  glutInitWindowSize(1280, 720);
  glutInitWindowPosition(40, 40);
  glutCreateWindow("Coastal Horizon - Living Marine Drive");
  initializeOpenGL();
  initializeObjects();
  glutDisplayFunc(display);
  glutReshapeFunc(reshape);
  glutKeyboardFunc(keyboard);
  glutSpecialFunc(specialKeys);
  glutTimerFunc(16, timer, 0);
  if (isFullScreen)
    glutFullScreen();
  glutMainLoop();
  return 0;
}
