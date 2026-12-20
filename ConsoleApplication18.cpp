// Ergonomic Posture Monitor
//
// Watches the laptop camera and warns the student when they sit too close to the
// screen, lean in, or slouch. Face width in pixels stands in for distance, and the
// face box centre against the frame centre stands in for a tilted head or a slouch,
// because a Haar cascade gives a face box but no pose.
//
// The pixel thresholds were tuned on the test laptop camera at a normal study
// distance, so they need re-tuning on another camera or resolution.

#define NOMINMAX
#include <opencv2/opencv.hpp>
#include <iostream>
#include <cmath>
#include <chrono>
#include <windows.h>

namespace {

const std::string kCascadePath =
    "C:/opencv/sources/data/haarcascades/haarcascade_frontalface_default.xml";

// Face width in pixels: below kMinWidth the student is too far from the screen,
// above kMaxWidth too close. kIdealWidth is the width the two limits sit around,
// and is only used for the reference number drawn next to the face.
const int kMinWidth = 115;
const int kIdealWidth = 137;
const int kMaxWidth = 165;

// Allowed drift of the face centre before it counts as a turned head (sideways)
// or a slouch (too low in the frame). Fractions of the frame, not pixels, so the
// rule still holds at another resolution.
const double kMaxSideDriftRatio = 0.18;
const double kMaxDropRatio = 0.14;

// A single bad frame must not buzz: the student has to hold the posture, and a
// long slouch gets a reminder every few seconds rather than a continuous tone.
const int kHoldSeconds = 3;
const int kBeepIntervalSeconds = 3;
const int kBeepFrequencyHz = 850;
const int kBeepDurationMs = 250;

const char* const kWindowTitle = "Ergonomic Posture Monitor - Step 3";

enum class PostureState { NoFace, Good, TooClose, TooFar, BadPosture };

// What one frame's face box says about the student, in frame pixels.
struct FaceMeasure {
    cv::Rect box;
    int width = 0;
    int offsetX = 0;   // face centre minus frame centre, sideways
    int dropY = 0;     // face centre minus frame centre, downwards
};

bool loadCascade(cv::CascadeClassifier& cascade, const std::string& path) {
    if (!cascade.load(path)) {
        std::cout << "Error: Could not load face cascade file!" << std::endl;
        return false;
    }
    return true;
}

bool openCamera(cv::VideoCapture& camera, int index) {
    camera.open(index);
    if (!camera.isOpened()) {
        std::cout << "Error: Cannot open camera!" << std::endl;
        return false;
    }
    return true;
}

// False when the camera hands back nothing, which is how the loop ends if the
// camera is unplugged while running.
bool grabFrame(cv::VideoCapture& camera, cv::Mat& frame) {
    camera >> frame;
    return !frame.empty();
}

// Greyscale plus histogram equalisation: the cascade was trained on fairly even
// lighting, and this keeps it working in a dim room.
void prepareFrame(const cv::Mat& frame, cv::Mat& gray) {
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    cv::equalizeHist(gray, gray);
}

// Keeps the biggest face only, so a face on a poster behind the student cannot
// take over the measurement.
bool findLargestFace(cv::CascadeClassifier& cascade, const cv::Mat& gray, cv::Rect& largest) {
    std::vector<cv::Rect> faces;
    cascade.detectMultiScale(gray, faces, 1.1, 4, 0, cv::Size(80, 80));
    if (faces.empty()) {
        return false;
    }
    largest = faces[0];
    for (size_t i = 1; i < faces.size(); ++i) {
        if (faces[i].area() > largest.area()) {
            largest = faces[i];
        }
    }
    return true;
}

FaceMeasure measureFace(const cv::Rect& face, const cv::Size& frameSize) {
    FaceMeasure measure;
    measure.box = face;
    measure.width = face.width;
    measure.offsetX = (face.x + face.width / 2) - frameSize.width / 2;
    measure.dropY = (face.y + face.height / 2) - frameSize.height / 2;
    return measure;
}

PostureState decideState(const FaceMeasure& measure, const cv::Size& frameSize) {
    if (measure.width > kMaxWidth) {
        return PostureState::TooClose;
    }
    if (measure.width < kMinWidth) {
        return PostureState::TooFar;
    }
    const bool headTurned = std::abs(measure.offsetX) > frameSize.width * kMaxSideDriftRatio;
    const bool slouching = measure.dropY > frameSize.height * kMaxDropRatio;
    if (headTurned || slouching) {
        return PostureState::BadPosture;
    }
    return PostureState::Good;
}

bool isBadPosture(PostureState state) {
    return state == PostureState::TooClose || state == PostureState::TooFar ||
           state == PostureState::BadPosture;
}

const char* stateText(PostureState state) {
    switch (state) {
    case PostureState::TooClose:
        return "TOO CLOSE - SIT BACK!";
    case PostureState::TooFar:
        return "TOO FAR - MOVE CLOSER";
    case PostureState::BadPosture:
        return "BAD POSTURE - ALIGN HEAD";
    case PostureState::Good:
        return "GOOD POSTURE";
    default:
        return "NO FACE DETECTED";
    }
}

cv::Scalar stateColor(PostureState state) {
    switch (state) {
    case PostureState::TooClose:
        return cv::Scalar(0, 0, 255);
    case PostureState::TooFar:
        return cv::Scalar(0, 215, 255);
    case PostureState::BadPosture:
        return cv::Scalar(0, 0, 255);
    case PostureState::Good:
        return cv::Scalar(0, 220, 0);
    default:
        return cv::Scalar(200, 200, 200);
    }
}

// Box around the face plus the measured width, so the student can see the number
// the thresholds are being compared against.
void drawFaceBox(cv::Mat& frame, const FaceMeasure& measure, const cv::Scalar& colour) {
    cv::rectangle(frame, measure.box, colour, 2);
    const std::string info = "Width: " + std::to_string(measure.width) +
                             " (Ref: " + std::to_string(kIdealWidth) + ")";
    cv::putText(frame, info, cv::Point(measure.box.x, std::max(25, measure.box.y - 10)),
                cv::FONT_HERSHEY_SIMPLEX, 0.55, colour, 2);
}

void drawStatusBar(cv::Mat& frame, PostureState state) {
    cv::rectangle(frame, cv::Point(0, 0), cv::Point(frame.cols, 45), cv::Scalar(30, 30, 30), -1);
    cv::putText(frame, stateText(state), cv::Point(15, 30), cv::FONT_HERSHEY_SIMPLEX, 0.8,
                stateColor(state), 2);
}

// Turns "bad posture right now" into "beep now", holding the beep back until the
// posture has lasted kHoldSeconds and keeping beeps at least kBeepIntervalSeconds
// apart so a long slouch is not one endless tone.
class AlertTimer {
public:
    AlertTimer()
        : active_(false),
          start_(std::chrono::steady_clock::now()),
          lastBeep_(std::chrono::steady_clock::now() - std::chrono::seconds(10)) {}

    bool shouldAlert(bool badPosture, std::chrono::steady_clock::time_point now) {
        if (!badPosture) {
            active_ = false;
            return false;
        }
        if (!active_) {
            active_ = true;
            start_ = now;
            return false;
        }
        const auto heldFor = std::chrono::duration_cast<std::chrono::seconds>(now - start_).count();
        const auto sinceLastBeep =
            std::chrono::duration_cast<std::chrono::seconds>(now - lastBeep_).count();
        if (heldFor >= kHoldSeconds && sinceLastBeep >= kBeepIntervalSeconds) {
            lastBeep_ = now;
            return true;
        }
        return false;
    }

private:
    bool active_;
    std::chrono::steady_clock::time_point start_;
    std::chrono::steady_clock::time_point lastBeep_;
};

}  // namespace

int main() {
    cv::CascadeClassifier faceCascade;
    if (!loadCascade(faceCascade, kCascadePath)) {
        return -1;
    }

    cv::VideoCapture camera;
    if (!openCamera(camera, 0)) {
        return -1;
    }

    AlertTimer alert;
    cv::Mat frame, gray;

    while (grabFrame(camera, frame)) {
        prepareFrame(frame, gray);

        PostureState state = PostureState::NoFace;
        FaceMeasure measure;
        cv::Rect face;
        if (findLargestFace(faceCascade, gray, face)) {
            measure = measureFace(face, frame.size());
            state = decideState(measure, frame.size());
            drawFaceBox(frame, measure, stateColor(state));
        }

        if (alert.shouldAlert(isBadPosture(state), std::chrono::steady_clock::now())) {
            Beep(kBeepFrequencyHz, kBeepDurationMs);
        }

        drawStatusBar(frame, state);
        cv::imshow(kWindowTitle, frame);

        if (cv::waitKey(1) == 27) {
            break;
        }
    }

    camera.release();
    cv::destroyAllWindows();
    return 0;
}
