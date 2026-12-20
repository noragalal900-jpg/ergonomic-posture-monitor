# Ergonomic Posture Monitor

A small C++ program for Windows that watches you through the laptop camera and warns you when you sit too close to the screen or slouch while studying.

## How it works

- OpenCV opens the laptop camera and reads frames.
- A Haar cascade (`haarcascade_frontalface_default.xml`) detects the face in each frame.
- The width of the detected face in pixels is used as a stand-in for distance from the screen: the closer you lean in, the wider the face appears.
- Thresholds: 115 px to 165 px, with 137 px as the ideal distance. Below 115 px the face is too far, above 165 px it is too close.
- The face is also checked for position in the frame: if its centre is far to the side or low in the picture, that counts as a tilted head or a slouched posture.
- After 3 seconds of bad posture the program plays an 850 Hz beep through `Beep()`, and repeats it at most once every 3 seconds while the posture stays bad.
- The status (GOOD POSTURE / TOO CLOSE / TOO FAR / BAD POSTURE / NO FACE DETECTED) is drawn on the video window, and the measured face width is shown next to the face.
- Press ESC to quit.

## Code layout

One file, `ConsoleApplication18.cpp`. `main()` is the camera loop; the work sits in small functions:

- `loadCascade`, `openCamera`, `grabFrame` - start-up and frame reading, each reporting its own error.
- `prepareFrame` - grey plus histogram equalisation, so detection holds up in a dim room.
- `findLargestFace` - the cascade scan, keeping only the biggest face.
- `measureFace`, `decideState` - face width and centre offset turned into one of the five states.
- `stateText`, `stateColor`, `drawFaceBox`, `drawStatusBar` - what the video window shows.
- `AlertTimer` - holds the beep back until the posture has lasted 3 s, then spaces repeats 3 s apart.

The numbers are named constants at the top of the file: `kMinWidth`, `kIdealWidth`, `kMaxWidth`, `kMaxSideDriftRatio`, `kMaxDropRatio`, `kHoldSeconds`, `kBeepIntervalSeconds`.

## Build and run

1. Install Visual Studio with the "Desktop development with C++" workload, and install OpenCV for Windows.
2. Create a C++ console project (this code was written in a project called `ConsoleApplication18`) and add `ConsoleApplication18.cpp` to it.
3. Point the project at your OpenCV folders, for example include `C:\opencv\build\include` and library `C:\opencv\build\x64\vc16\lib`, and link `opencv_world4xx.lib`.
4. Set `kCascadePath` in the code to your own copy of `haarcascade_frontalface_default.xml` (the default in the code is `C:/opencv/sources/data/haarcascades/haarcascade_frontalface_default.xml`).
5. Build for Debug x64 and run. Allow camera access if Windows asks.
6. Press ESC to close the program.

## Notes

- Face width in pixels depends on the camera and the resolution, so the 115-165-137 numbers may need small changes on another laptop.
- The program was tested on a laptop camera at a normal study distance.
