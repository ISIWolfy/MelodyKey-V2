# MelodyKey

> **Music at your fingertips.** A sleek, distraction-free virtual piano built right into your desktop.

Hey there! Welcome to **MelodyKey** (v2 - "Premium Dark" Edition). 

MelodyKey is a lightweight, ultra-responsive virtual piano built entirely from scratch in C using **Raylib**. It transforms your standard QWERTY keyboard or mouse into a responsive 13-key musical instrument. 

No heavy engines, no gigabytes of bloated frameworks—just pure, efficient C code doing what it does best: making beautiful music on the fly.

---

## The Cool Stuff Under the Hood

Most virtual instruments just play static audio clips. MelodyKey does things a bit differently:

* ** Premium Dark Mode:** Features a gorgeous, deep navy gradient background with custom vignette framing and a smooth, cinematic fade-in when you launch the app.
* ** Math-to-Audio Synthesis:** Generates pure mathematical sine waves in real-time. By applying an exponential decay envelope, the notes fade out naturally—say goodbye to harsh digital buzzers or weird audio pops.
* ** Breathing World:** A subtle, slow-drifting background particle field moves while you play, giving the app an atmospheric, live studio vibe.
* ** Visual Easing:** Keys don't just flash on and off. Thanks to a bit of linear interpolation math, keys physically sink when pressed and emit a multi-layered "bloom" glow that softly melts away upon release.
* ** Live Dashboard:** Keeps you in the zone with a glowing top-left "READY/PLAYING" status indicator and a dynamic "Now Playing" note display in the corner.

---

##  Jam Guide: The Controls

###  The White Keys (C4 - C5)
| Note | C4 | D4 | E4 | F4 | G4 | A4 | B4 | C5 |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Press** | **A** | **S** | **D** | **F** | **G** | **H** | **J** | **K** |

###  The Black Keys (Sharps)
| Note | C#4 | D#4 | | F#4 | G#4 | A#4 |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Press** | **W** | **E** | | **T** | **Y** | **U** |

*Note: Just like an acoustic piano, there are no sharp keys between E–F and B–C. You can also click the keys directly with your mouse—the code is smart enough to know if you're hitting a black key or the white key underneath it!*

---

## What You Need First

Before we build this, make sure you have:
1. A C compiler installed (like `gcc`)
2. The **Raylib** library (v6.0 or compatible) set up on your machine

---

## Let's Build and Run It!

Fire up your terminal or command prompt, drop into your project folder, and paste these commands:

### 1. Compile the Source
```bash
gcc MelodyKeys.c -o MelodyKeys.exe -L. -lraylib -lopengl32 -lgdi32 -lwinmm
