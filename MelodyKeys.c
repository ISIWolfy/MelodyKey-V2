/* ============================================================
   MelodyKey - Virtual Piano  (v2 - "Premium Dark" edition)
   Language : C
   Library  : Raylib
   Features : 13 keys (8 white, 5 black, C4-C5)
              Mouse click input
              Keyboard key input (A S D F G H J K / W E T Y U)
              Real-time sine wave audio generation
              Dark navy gradient background + vignette
              Slow floating glow particles
              Soft key shadows, glow-on-press (color fades
                bright -> medium -> normal), tiny press-down
                animation
              Live "Now Playing" note readout + status dot
              Window fade-in on startup
   ============================================================ */

#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

/* ---------------- Configuration constants ---------------- */
#define NUM_WHITE_KEYS   8
#define NUM_BLACK_KEYS   5
#define WHITE_KEY_WIDTH  80
#define WHITE_KEY_HEIGHT 300
#define BLACK_KEY_WIDTH  50
#define BLACK_KEY_HEIGHT 180
#define SCREEN_WIDTH     900
#define SCREEN_HEIGHT    600
#define SAMPLE_RATE      44100
#define MAX_SAMPLES      (SAMPLE_RATE * 2)   /* 2 seconds of audio per note */
#define NUM_PARTICLES    12

/* ---------------- Palette ---------------- */
/* Kept intentionally small & consistent - no rainbow colors. */
#define COLOR_NAVY_TOP     (Color){ 12, 18, 38, 255 }   /* deep navy blue   */
#define COLOR_NAVY_BOTTOM  (Color){ 3, 4, 10, 255 }     /* almost black     */
#define COLOR_ACCENT_BLUE  (Color){ 70, 150, 255, 255 } /* electric blue    */
#define COLOR_WHITE_GLOW   (Color){ 120, 220, 255, 255 }/* cyan / light blue*/
#define COLOR_BLACK_GLOW   (Color){ 160, 90, 255, 255 } /* purple / violet  */
#define COLOR_FOOTER_GRAY  (Color){ 150, 150, 160, 255 }

/* ---------------- Data structures ---------------- */

/* Each piano key (white or black) is represented by this struct */
typedef struct PianoKey {
    int         keyboardButton; /* which laptop key triggers this note (KEY_A, KEY_S...) */
    float       frequency;      /* frequency of the note in Hz (261.63 = C4, etc.)        */
    const char *noteName;       /* label shown in the "Now Playing" readout, e.g. "C4"    */
    bool        isPressed;      /* true while the key is currently being pressed          */
    bool        wasPressed;     /* state from the previous frame (used to detect a NEW press) */
    bool        isBlackKey;     /* true = black key, false = white key                    */
    int         xPosition;      /* x coordinate where this key is drawn on screen         */
    float       glow;           /* 0..1 glow intensity, eases toward pressed/released target */
    float       pressOffset;    /* 0..3 px, animates the key sinking down when pressed    */
    Sound       sound;          /* pre-generated sine wave sound for this note            */
} PianoKey;

/* A tiny slow-moving glowing dot drifting in the background. Purely decorative. */
typedef struct Particle {
    float x, y;
    float vx, vy;
    float radius;
    float alpha;      /* base glow strength, varies per particle so they don't look uniform */
} Particle;

/* ----------------------------------------------------------
   Generates a sine wave tone for a given frequency.
   An exponential decay envelope is applied so the note fades
   out naturally instead of sounding like a flat buzzer.
   ---------------------------------------------------------- */
Sound GenerateToneSound(float frequency) {
    int sampleCount = MAX_SAMPLES;
    short *samples = (short *)malloc(sampleCount * sizeof(short));

    for (int i = 0; i < sampleCount; i++) {
        float t = (float)i / SAMPLE_RATE;
        float envelope = expf(-2.0f * t);                       /* decay over time   */
        float value = sinf(2.0f * PI * frequency * t) * envelope; /* sine wave samples */
        samples[i] = (short)(value * 32000);
    }

    Wave wave   = { 0 };
    wave.frameCount = sampleCount;
    wave.sampleRate = SAMPLE_RATE;
    wave.sampleSize = 16;
    wave.channels   = 1;
    wave.data       = samples;

    Sound sound = LoadSoundFromWave(wave);
    free(samples);  /* LoadSoundFromWave copies the data internally, safe to free */
    return sound;
}

/* ----------------------------------------------------------
   Small helper: linear interpolation between two floats.
   Used everywhere for smooth "easing" animations instead of
   instant jumps (glow fade, press-down offset, window fade-in).
   ---------------------------------------------------------- */
float Ease(float current, float target, float speed) {
    return current + (target - current) * speed;
}

/* ----------------------------------------------------------
   Draws a soft layered "bloom" behind a key rectangle.
   Several rounded rectangles are stacked, each bigger and more
   transparent than the last, so the glow fades outward smoothly
   instead of having a hard edge.
   ---------------------------------------------------------- */
void DrawKeyGlow(Rectangle keyRect, Color glowColor, float intensity) {
    if (intensity <= 0.02f) return;

    const int   layers    = 4;
    const float maxExpand = 14.0f; /* how far the glow reaches beyond the key edge */

    for (int layer = layers; layer >= 1; layer--) {
        float expand      = (maxExpand / layers) * layer;
        float layerAlpha   = intensity * (0.10f * (layers - layer + 1));
        Color c = Fade(glowColor, layerAlpha);

        Rectangle glowRect = {
            keyRect.x - expand,
            keyRect.y - expand,
            keyRect.width  + expand * 2,
            keyRect.height + expand * 2
        };
        DrawRectangleRounded(glowRect, 0.35f, 8, c);
    }
}

/* ----------------------------------------------------------
   Draws a soft drop shadow beneath a key so the keyboard
   "pops" off the dark background instead of looking flat.
   ---------------------------------------------------------- */
void DrawKeyShadow(Rectangle keyRect) {
    Rectangle shadowRect = { keyRect.x + 3, keyRect.y + 5, keyRect.width, keyRect.height };
    DrawRectangleRounded(shadowRect, 0.15f, 6, Fade(BLACK, 0.35f));
}

int main(void) {

    /* ---------------- Step 1: Initialize window + audio ---------------- */
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "MelodyKey | Music at your fingertips");
    InitAudioDevice();
    SetTargetFPS(60);

    /* ---------------- Step 2: Define white keys (C4 to C5) ---------------- */
    /* Keyboard mapping: A S D F G H J K */
    PianoKey whiteKeys[NUM_WHITE_KEYS] = {
        { KEY_A, 261.63f, "C4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_S, 293.66f, "D4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_D, 329.63f, "E4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_F, 349.23f, "F4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_G, 392.00f, "G4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_H, 440.00f, "A4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_J, 493.88f, "B4", false, false, false, 0, 0.0f, 0.0f },
        { KEY_K, 523.25f, "C5", false, false, false, 0, 0.0f, 0.0f }
    };

    /* ---------------- Step 3: Define black keys (sharps) ---------------- */
    /* Keyboard mapping: W E T Y U  (no black key between E-F and B-C, like a real piano) */
    PianoKey blackKeys[NUM_BLACK_KEYS] = {
        { KEY_W, 277.18f, "C#4", false, false, true, 0, 0.0f, 0.0f },
        { KEY_E, 311.13f, "D#4", false, false, true, 0, 0.0f, 0.0f },
        { KEY_T, 369.99f, "F#4", false, false, true, 0, 0.0f, 0.0f },
        { KEY_Y, 415.30f, "G#4", false, false, true, 0, 0.0f, 0.0f },
        { KEY_U, 466.16f, "A#4", false, false, true, 0, 0.0f, 0.0f }
    };

    /* ---------------- Step 4: Pre-generate sound for every key ---------------- */
    /* Doing this once up front avoids any lag/delay when a key is pressed during play */
    for (int i = 0; i < NUM_WHITE_KEYS; i++) {
        whiteKeys[i].sound = GenerateToneSound(whiteKeys[i].frequency);
    }
    for (int i = 0; i < NUM_BLACK_KEYS; i++) {
        blackKeys[i].sound = GenerateToneSound(blackKeys[i].frequency);
    }

    /* ---------------- Step 5: Calculate key screen positions ---------------- */
    int startX = (SCREEN_WIDTH - (NUM_WHITE_KEYS * WHITE_KEY_WIDTH)) / 2;
    for (int i = 0; i < NUM_WHITE_KEYS; i++) {
        whiteKeys[i].xPosition = startX + (i * WHITE_KEY_WIDTH);
    }

    /* Each black key sits centered on the boundary AFTER the given white key index */
    int blackKeyWhiteIndex[NUM_BLACK_KEYS] = {0, 1, 3, 4, 5};
    for (int i = 0; i < NUM_BLACK_KEYS; i++) {
        int wIndex = blackKeyWhiteIndex[i];
        blackKeys[i].xPosition = whiteKeys[wIndex].xPosition + WHITE_KEY_WIDTH - (BLACK_KEY_WIDTH / 2);
    }

    int keyboardY = 180; /* fixed, leaves clean room for header above and guide/footer below */

    /* ---------------- Step 6: Seed the background particles ---------------- */
    Particle particles[NUM_PARTICLES];
    for (int i = 0; i < NUM_PARTICLES; i++) {
        particles[i].x      = (float)(rand() % SCREEN_WIDTH);
        particles[i].y      = (float)(rand() % SCREEN_HEIGHT);
        particles[i].vx     = ((rand() % 100) / 100.0f - 0.5f) * 6.0f;  /* very slow drift */
        particles[i].vy     = ((rand() % 100) / 100.0f - 0.5f) * 6.0f;
        particles[i].radius = 1.0f + (rand() % 100) / 60.0f;            /* 1 - ~2.6 px     */
        particles[i].alpha  = 0.25f + (rand() % 100) / 300.0f;           /* subtle, varied  */
    }

    double startTime = GetTime(); /* used for the 1-second fade-in on launch */

    /* ============================================================
       MAIN GAME LOOP - runs continuously at 60 FPS until window closes
       ============================================================ */
    while (!WindowShouldClose()) {

        float dt = GetFrameTime();
        Vector2 mousePos  = GetMousePosition();
        bool    mouseDown = IsMouseButtonDown(MOUSE_LEFT_BUTTON);

        /* ---- Drift the background particles and wrap them around the screen ---- */
        for (int i = 0; i < NUM_PARTICLES; i++) {
            particles[i].x += particles[i].vx * dt;
            particles[i].y += particles[i].vy * dt;
            if (particles[i].x < 0) particles[i].x = SCREEN_WIDTH;
            if (particles[i].x > SCREEN_WIDTH) particles[i].x = 0;
            if (particles[i].y < 0) particles[i].y = SCREEN_HEIGHT;
            if (particles[i].y > SCREEN_HEIGHT) particles[i].y = 0;
        }

        /* ---- Update black keys first (they are drawn on top, so check them first) ---- */
        for (int i = 0; i < NUM_BLACK_KEYS; i++) {
            Rectangle keyRect = { (float)blackKeys[i].xPosition, (float)keyboardY,
                                   (float)BLACK_KEY_WIDTH, (float)BLACK_KEY_HEIGHT };
            bool mouseOver       = CheckCollisionPointRec(mousePos, keyRect);
            bool keyboardPressed = IsKeyDown(blackKeys[i].keyboardButton);

            blackKeys[i].wasPressed = blackKeys[i].isPressed;
            blackKeys[i].isPressed  = keyboardPressed || (mouseOver && mouseDown);

            /* Play the note only on the exact frame it becomes pressed,
               not every frame while held down */
            if (blackKeys[i].isPressed && !blackKeys[i].wasPressed) {
                PlaySound(blackKeys[i].sound);
            }

            /* Glow: snaps up quickly on press, eases down slowly after release
               (this is what gives the "bright -> medium -> normal" fade feel) */
            float glowTarget = blackKeys[i].isPressed ? 1.0f : 0.0f;
            float glowSpeed  = blackKeys[i].isPressed ? 0.6f : 0.06f;
            blackKeys[i].glow = Ease(blackKeys[i].glow, glowTarget, glowSpeed);

            /* Press-down animation: key sinks 3px then eases back up */
            float offsetTarget = blackKeys[i].isPressed ? 3.0f : 0.0f;
            blackKeys[i].pressOffset = Ease(blackKeys[i].pressOffset, offsetTarget, 0.4f);
        }

        /* ---- Update white keys, ignoring areas covered by black keys ---- */
        for (int i = 0; i < NUM_WHITE_KEYS; i++) {
            Rectangle keyRect = { (float)whiteKeys[i].xPosition, (float)keyboardY,
                                   (float)WHITE_KEY_WIDTH, (float)WHITE_KEY_HEIGHT };
            bool mouseOver = CheckCollisionPointRec(mousePos, keyRect);

            /* Check whether the mouse is actually over a black key sitting on top */
            bool overBlackKey = false;
            for (int j = 0; j < NUM_BLACK_KEYS; j++) {
                Rectangle blackRect = { (float)blackKeys[j].xPosition, (float)keyboardY,
                                         (float)BLACK_KEY_WIDTH, (float)BLACK_KEY_HEIGHT };
                if (CheckCollisionPointRec(mousePos, blackRect)) {
                    overBlackKey = true;
                    break;
                }
            }

            bool keyboardPressed = IsKeyDown(whiteKeys[i].keyboardButton);

            whiteKeys[i].wasPressed = whiteKeys[i].isPressed;
            whiteKeys[i].isPressed  = keyboardPressed || (mouseOver && !overBlackKey && mouseDown);

            if (whiteKeys[i].isPressed && !whiteKeys[i].wasPressed) {
                PlaySound(whiteKeys[i].sound);
            }

            float glowTarget = whiteKeys[i].isPressed ? 1.0f : 0.0f;
            float glowSpeed  = whiteKeys[i].isPressed ? 0.6f : 0.06f;
            whiteKeys[i].glow = Ease(whiteKeys[i].glow, glowTarget, glowSpeed);

            float offsetTarget = whiteKeys[i].isPressed ? 2.0f : 0.0f;
            whiteKeys[i].pressOffset = Ease(whiteKeys[i].pressOffset, offsetTarget, 0.4f);
        }

        /* ---- Work out what to show in the "Now Playing" readout ---- */
        const char *currentNote = NULL;
        bool anyPressed = false;
        for (int i = 0; i < NUM_BLACK_KEYS && currentNote == NULL; i++) {
            if (blackKeys[i].isPressed) { currentNote = blackKeys[i].noteName; anyPressed = true; }
        }
        for (int i = 0; i < NUM_WHITE_KEYS && currentNote == NULL; i++) {
            if (whiteKeys[i].isPressed) { currentNote = whiteKeys[i].noteName; anyPressed = true; }
        }
        if (anyPressed == false) {
            for (int i = 0; i < NUM_BLACK_KEYS; i++) if (blackKeys[i].isPressed) anyPressed = true;
            for (int i = 0; i < NUM_WHITE_KEYS; i++) if (whiteKeys[i].isPressed) anyPressed = true;
        }

        /* ---------------- Draw everything ---------------- */
        BeginDrawing();

        /* 1) Dark navy gradient background - premium look instead of flat color */
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_NAVY_TOP, COLOR_NAVY_BOTTOM);

        /* 2) Subtle vignette: darken the four edges so the center draws the eye */
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 90, Fade(BLACK, 0.55f), Fade(BLACK, 0.0f));
        DrawRectangleGradientV(0, SCREEN_HEIGHT - 90, SCREEN_WIDTH, 90, Fade(BLACK, 0.0f), Fade(BLACK, 0.55f));
        DrawRectangleGradientH(0, 0, 90, SCREEN_HEIGHT, Fade(BLACK, 0.45f), Fade(BLACK, 0.0f));
        DrawRectangleGradientH(SCREEN_WIDTH - 90, 0, 90, SCREEN_HEIGHT, Fade(BLACK, 0.0f), Fade(BLACK, 0.45f));

        /* 3) Tiny floating glow particles (slow, few, soft - not fireworks) */
        for (int i = 0; i < NUM_PARTICLES; i++) {
            Vector2 p = { particles[i].x, particles[i].y };
            DrawCircleV(p, particles[i].radius * 3.0f, Fade(COLOR_WHITE_GLOW, particles[i].alpha * 0.15f));
            DrawCircleV(p, particles[i].radius, Fade(COLOR_WHITE_GLOW, particles[i].alpha));
        }

        /* 4) Header: title + tagline, centered */
        const char *title   = "MelodyKey";
        const char *tagline = "Music at your fingertips.";
        int titleFontSize   = 44;
        int taglineFontSize = 18;
        int titleWidth      = MeasureText(title, titleFontSize);
        int taglineWidth    = MeasureText(tagline, taglineFontSize);
        DrawText(title, (SCREEN_WIDTH - titleWidth) / 2, 30, titleFontSize, COLOR_ACCENT_BLUE);
        DrawText(tagline, (SCREEN_WIDTH - taglineWidth) / 2, 82, taglineFontSize, RAYWHITE);

        /* 5) Status indicator (top-left): a small dot + READY / PLAYING label */
        Color statusColor = anyPressed ? COLOR_WHITE_GLOW : (Color){ 90, 220, 140, 255 };
        const char *statusLabel = anyPressed ? "PLAYING" : "READY";
        DrawCircle(36, 30, 7, statusColor);
        DrawCircle(36, 30, 12, Fade(statusColor, 0.25f)); /* soft halo around the dot */
        DrawText(statusLabel, 52, 22, 16, RAYWHITE);

        /* 6) Live note display (top-right) */
        char noteText[32];
        if (anyPressed && currentNote != NULL) {
            snprintf(noteText, sizeof(noteText), "Now Playing: %s", currentNote);
        } else {
            snprintf(noteText, sizeof(noteText), "Ready");
        }
        int noteTextWidth = MeasureText(noteText, 18);
        DrawText(noteText, SCREEN_WIDTH - noteTextWidth - 30, 26, 18, COLOR_WHITE_GLOW);

        /* 7) White keys - shadow, glow, key body, press animation */
        for (int i = 0; i < NUM_WHITE_KEYS; i++) {
            Rectangle keyRect = {
                (float)whiteKeys[i].xPosition,
                (float)keyboardY + whiteKeys[i].pressOffset,
                (float)WHITE_KEY_WIDTH,
                (float)WHITE_KEY_HEIGHT
            };

            DrawKeyShadow(keyRect);
            DrawKeyGlow(keyRect, COLOR_WHITE_GLOW, whiteKeys[i].glow);

            Color keyColor = ColorLerp(RAYWHITE, (Color){ 210, 240, 255, 255 }, whiteKeys[i].glow);
            DrawRectangleRounded(keyRect, 0.06f, 6, keyColor);
            DrawRectangleRoundedLines(keyRect, 0.06f, 6, (Color){ 190, 190, 200, 255 });
        }

        /* 8) Black keys - drawn on top (foreground layer), with glossy highlight */
        for (int i = 0; i < NUM_BLACK_KEYS; i++) {
            Rectangle keyRect = {
                (float)blackKeys[i].xPosition,
                (float)keyboardY + blackKeys[i].pressOffset,
                (float)BLACK_KEY_WIDTH,
                (float)BLACK_KEY_HEIGHT
            };

            DrawKeyShadow(keyRect);
            DrawKeyGlow(keyRect, COLOR_BLACK_GLOW, blackKeys[i].glow);

            Color charcoal = (Color){ 28, 28, 34, 255 };
            Color keyColor = ColorLerp(charcoal, (Color){ 90, 60, 130, 255 }, blackKeys[i].glow);
            DrawRectangleRounded(keyRect, 0.10f, 6, keyColor);

            /* Small glossy highlight near the top of the black key */
            Rectangle glossRect = { keyRect.x + 6, keyRect.y + 6, keyRect.width - 12, keyRect.height * 0.18f };
            DrawRectangleRounded(glossRect, 0.5f, 6, Fade(RAYWHITE, 0.10f));
        }

        /* 9) Keyboard guide - centered, dark, slightly bold (drawn twice, offset by 1px) */
        const char *guideText = "Keys:  A S D F G H J K  (white)      W E T Y U  (black)";
        int guideFontSize = 16;
        int guideWidth = MeasureText(guideText, guideFontSize);
        int guideX = (SCREEN_WIDTH - guideWidth) / 2;
        int guideY = keyboardY + WHITE_KEY_HEIGHT + 20;
        Color guideColor = (Color){ 210, 210, 220, 255 };
        DrawText(guideText, guideX + 1, guideY, guideFontSize, guideColor);
        DrawText(guideText, guideX, guideY, guideFontSize, guideColor); /* faux-bold overlay */

        /* 10) Footer - bottom center, light gray, small */
        const char *footerText = "Developed by Eraj Khan";
        int footerFontSize = 14;
        int footerWidth = MeasureText(footerText, footerFontSize);
        DrawText(footerText, (SCREEN_WIDTH - footerWidth) / 2, SCREEN_HEIGHT - 30, footerFontSize, COLOR_FOOTER_GRAY);

        /* 11) Window fade-in: black overlay eases from opaque to transparent over 1 second */
        double elapsed = GetTime() - startTime;
        if (elapsed < 1.0) {
            float fadeFactor = 1.0f - (float)elapsed; /* 1.0 -> 0.0 over the first second */
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, fadeFactor));
        }

        EndDrawing();
    }

    /* ---------------- Cleanup ---------------- */
    for (int i = 0; i < NUM_WHITE_KEYS; i++) UnloadSound(whiteKeys[i].sound);
    for (int i = 0; i < NUM_BLACK_KEYS; i++) UnloadSound(blackKeys[i].sound);

    CloseAudioDevice();
    CloseWindow();

    return 0;
}