#define NOMINMAX
#include <opencv2/opencv.hpp>
#include <iostream>
#include <cmath>
#include <chrono>
#include <windows.h>

int main() {
    cv::CascadeClassifier faceCascade;
    std::string cascadePath = "C:/opencv/sources/data/haarcascades/haarcascade_frontalface_default.xml";

    if (!faceCascade.load(cascadePath)) {
        std::cout << "Error: Could not load face cascade file!" << std::endl;
        return -1;
    }

    cv::VideoCapture cap(0);
    if (!cap.isOpened()) {
        std::cout << "Error: Cannot open camera!" << std::endl;
        return -1;
    }

    const int idealWidth = 137;
    const int minWidth = 115;
    const int maxWidth = 165;

    bool isBadPostureActive = false;
    auto badStartTime = std::chrono::steady_clock::now();
    auto lastBeepTime = std::chrono::steady_clock::now() - std::chrono::seconds(10);

    cv::Mat frame, gray;
    while (true) {
        cap >> frame;
        if (frame.empty()) break;

        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
        cv::equalizeHist(gray, gray);

        std::vector<cv::Rect> faces;
        faceCascade.detectMultiScale(gray, faces, 1.1, 4, 0, cv::Size(80, 80));

        std::string status = "NO FACE DETECTED";
        cv::Scalar statusColor(200, 200, 200);
        bool currentFrameBad = false;

        int frameCenterX = frame.cols / 2;
        int frameCenterY = frame.rows / 2;

        if (!faces.empty()) {
            cv::Rect face = faces[0];
            for (size_t i = 1; i < faces.size(); i++) {
                if (faces[i].area() > face.area()) {
                    face = faces[i];
                }
            }

            int faceCenterX = face.x + face.width / 2;
            int faceCenterY = face.y + face.height / 2;

            bool tooClose = face.width > maxWidth;
            bool tooFar = face.width < minWidth;
            bool tiltedOrSlouched = (std::abs(faceCenterX - frameCenterX) > frame.cols * 0.18) ||
                (faceCenterY > frameCenterY + frame.rows * 0.14);

            if (tooClose) {
                status = "TOO CLOSE - SIT BACK!";
                statusColor = cv::Scalar(0, 0, 255);
                currentFrameBad = true;
            }
            else if (tooFar) {
                status = "TOO FAR - MOVE CLOSER";
                statusColor = cv::Scalar(0, 215, 255);
                currentFrameBad = true;
            }
            else if (tiltedOrSlouched) {
                status = "BAD POSTURE - ALIGN HEAD";
                statusColor = cv::Scalar(0, 0, 255);
                currentFrameBad = true;
            }
            else {
                status = "GOOD POSTURE";
                statusColor = cv::Scalar(0, 220, 0);
                currentFrameBad = false;
            }

            cv::rectangle(frame, face, statusColor, 2);
            std::string info = "Width: " + std::to_string(face.width) + " (Ref: " + std::to_string(idealWidth) + ")";
            cv::putText(frame, info, cv::Point(face.x, std::max(25, face.y - 10)),
                cv::FONT_HERSHEY_SIMPLEX, 0.55, statusColor, 2);
        }

        auto now = std::chrono::steady_clock::now();

        if (currentFrameBad) {
            if (!isBadPostureActive) {
                isBadPostureActive = true;
                badStartTime = now;
            }
            else {
                auto badDurationSec = std::chrono::duration_cast<std::chrono::seconds>(now - badStartTime).count();
                auto sinceLastBeepSec = std::chrono::duration_cast<std::chrono::seconds>(now - lastBeepTime).count();

                if (badDurationSec >= 3 && sinceLastBeepSec >= 3) {
                    Beep(850, 250);
                    lastBeepTime = now;
                }
            }
        }
        else {
            isBadPostureActive = false;
        }

        cv::rectangle(frame, cv::Point(0, 0), cv::Point(frame.cols, 45), cv::Scalar(30, 30, 30), -1);
        cv::putText(frame, status, cv::Point(15, 30),
            cv::FONT_HERSHEY_SIMPLEX, 0.8, statusColor, 2);

        cv::imshow("Ergonomic Posture Monitor - Step 3", frame);

        if (cv::waitKey(1) == 27) break;
    }

    cap.release();
    cv::destroyAllWindows();
    return 0;
}
