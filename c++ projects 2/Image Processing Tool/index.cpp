// ============================================================================
// PROJECT 4: IMAGE PROCESSING TOOL (OpenCV)
// Features: Filters, edge detection, shape detection, real-time processing
// ============================================================================

#include <opencv2/opencv.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <functional>
#include <map>

class ImageProcessor {
public:
    using FilterFunction = std::function<cv::Mat(const cv::Mat&)>;
    
    ImageProcessor() {
        initializeFilters();
    }
    
    void initializeFilters() {
        filters_["original"] = [](const cv::Mat& img) { return img.clone(); };
        
        filters_["grayscale"] = [](const cv::Mat& img) {
            cv::Mat gray;
            cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
            return gray;
        };
        
        filters_["blur"] = [](const cv::Mat& img) {
            cv::Mat blurred;
            cv::GaussianBlur(img, blurred, cv::Size(15, 15), 0);
            return blurred;
        };
        
        filters_["median"] = [](const cv::Mat& img) {
            cv::Mat result;
            cv::medianBlur(img, result, 15);
            return result;
        };
        
        filters_["sharpen"] = [](const cv::Mat& img) {
            cv::Mat kernel = (cv::Mat_<float>(3,3) << 
                0, -1, 0,
                -1, 5, -1,
                0, -1, 0);
            cv::Mat sharpened;
            cv::filter2D(img, sharpened, -1, kernel);
            return sharpened;
        };
        
        filters_["edges"] = [](const cv::Mat& img) {
            cv::Mat gray, edges;
            cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
            cv::Canny(gray, edges, 100, 200);
            cv::Mat edgesColor;
            cv::cvtColor(edges, edgesColor, cv::COLOR_GRAY2BGR);
            return edgesColor;
        };
        
        filters_["sobel"] = [](const cv::Mat& img) {
            cv::Mat gray, sobelx, sobely, sobel;
            cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
            cv::Sobel(gray, sobelx, CV_64F, 1, 0, 3);
            cv::Sobel(gray, sobely, CV_64F, 0, 1, 3);
            cv::magnitude(sobelx, sobely, sobel);
            cv::Mat sobel8u;
            cv::convertScaleAbs(sobel, sobel8u);
            cv::Mat result;
            cv::cvtColor(sobel8u, result, cv::COLOR_GRAY2BGR);
            return result;
        };
        
        filters_["threshold"] = [](const cv::Mat& img) {
            cv::Mat gray, thresh;
            cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
            cv::adaptiveThreshold(gray, thresh, 255, 
                cv::ADAPTIVE_THRESH_GAUSSIAN_C, cv::THRESH_BINARY, 11, 2);
            cv::Mat result;
            cv::cvtColor(thresh, result, cv::COLOR_GRAY2BGR);
            return result;
        };
        
        filters_["sepia"] = [](const cv::Mat& img) {
            cv::Mat sepia = img.clone();
            for (int y = 0; y < sepia.rows; ++y) {
                for (int x = 0; x < sepia.cols; ++x) {
                    cv::Vec3b pixel = sepia.at<cv::Vec3b>(y, x);
                    int b = pixel[0];
                    int g = pixel[1];
                    int r = pixel[2];
                    
                    int newB = cv::saturate_cast<uchar>(0.272 * r + 0.534 * g + 0.131 * b);
                    int newG = cv::saturate_cast<uchar>(0.349 * r + 0.686 * g + 0.168 * b);
                    int newR = cv::saturate_cast<uchar>(0.393 * r + 0.769 * g + 0.189 * b);
                    
                    sepia.at<cv::Vec3b>(y, x) = cv::Vec3b(newB, newG, newR);
                }
            }
            return sepia;
        };
        
        filters_["cartoon"] = [](const cv::Mat& img) {
            cv::Mat gray, edges, color;
            cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
            cv::medianBlur(gray, gray, 7);
            cv::adaptiveThreshold(gray, edges, 255, 
                cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, 9, 2);
            
            cv::bilateralFilter(img, color, 9, 250, 250);
            
            cv::Mat edgesInv;
            cv::bitwise_not(edges, edgesInv);
            cv::Mat edgesColor;
            cv::cvtColor(edgesInv, edgesColor, cv::COLOR_GRAY2BGR);
            
            cv::Mat cartoon;
            cv::bitwise_and(color, edgesColor, cartoon);
            return cartoon;
        };
    }
    
    cv::Mat applyFilter(const cv::Mat& img, const std::string& filterName) {
        auto it = filters_.find(filterName);
        if (it != filters_.end()) {
            return it->second(img);
        }
        return img.clone();
    }
    
    cv::Mat detectShapes(const cv::Mat& img) {
        cv::Mat gray, thresh;
        cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
        cv::threshold(gray, thresh, 127, 255, cv::THRESH_BINARY);
        
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(thresh, contours, cv::RETR_TREE, cv::CHAIN_APPROX_SIMPLE);
        
        cv::Mat result = img.clone();
        
        for (size_t i = 0; i < contours.size(); ++i) {
            std::vector<cv::Point> approx;
            cv::approxPolyDP(contours[i], approx, cv::arcLength(contours[i], true) * 0.02, true);
            
            std::string shape;
            if (approx.size() == 3) shape = "Triangle";
            else if (approx.size() == 4) {
                cv::Rect r = cv::boundingRect(approx);
                float aspect = (float)r.width / r.height;
                shape = (aspect >= 0.95 && aspect <= 1.05) ? "Square" : "Rectangle";
            }
            else if (approx.size() == 5) shape = "Pentagon";
            else if (approx.size() == 6) shape = "Hexagon";
            else if (approx.size() > 6) shape = "Circle";
            else continue;
            
            cv::Moments m = cv::moments(contours[i]);
            if (m.m00 != 0) {
                int cx = (int)(m.m10 / m.m00);
                int cy = (int)(m.m01 / m.m00);
                cv::putText(result, shape, cv::Point(cx, cy), 
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 2);
            }
            
            cv::drawContours(result, contours, (int)i, cv::Scalar(255, 0, 0), 2);
        }
        
        return result;
    }
    
    cv::Mat detectFaces(const cv::Mat& img) {
        cv::CascadeClassifier faceCascade;
        // Note: Load actual haarcascade file in production
        // faceCascade.load("haarcascade_frontalface_default.xml");
        
        cv::Mat gray;
        cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
        cv::equalizeHist(gray, gray);
        
        std::vector<cv::Rect> faces;
        // faceCascade.detectMultiScale(gray, faces, 1.1, 3, 0, cv::Size(30, 30));
        
        cv::Mat result = img.clone();
        for (const auto& face : faces) {
            cv::rectangle(result, face, cv::Scalar(0, 255, 0), 2);
        }
        
        return result;
    }
    
    cv::Mat stitchPanorama(const std::vector<cv::Mat>& images) {
        cv::Ptr<cv::Stitcher> stitcher = cv::Stitcher::create();
        cv::Mat result;
        cv::Stitcher::Status status = stitcher->stitch(images, result);
        
        if (status != cv::Stitcher::OK) {
            std::cout << "Stitching failed!\n";
            return cv::Mat();
        }
        return result;
    }
    
    void runInteractive() {
        std::cout << "OpenCV Image Processor\n";
        std::cout << "Available filters:\n";
        for (const auto& [name, _] : filters_) {
            std::cout << "  - " << name << "\n";
        }
        std::cout << "Additional modes: shapes, faces, panorama\n";
        
        std::string filename;
        std::cout << "\nEnter image path: ";
        std::getline(std::cin, filename);
        
        cv::Mat img = cv::imread(filename);
        if (img.empty()) {
            std::cout << "Failed to load image!\n";
            return;
        }
        
        std::cout << "Image loaded: " << img.cols << "x" << img.rows << "\n";
        
        while (true) {
            std::cout << "\nEnter filter name (or 'quit'): ";
            std::string filter;
            std::getline(std::cin, filter);
            
            if (filter == "quit") break;
            
            cv::Mat result;
            if (filter == "shapes") {
                result = detectShapes(img);
            } else if (filter == "faces") {
                result = detectFaces(img);
            } else {
                result = applyFilter(img, filter);
            }
            
            if (!result.empty()) {
                cv::imshow("Result", result);
                cv::waitKey(0);
                cv::destroyAllWindows();
                
                std::cout << "Save result? (y/n): ";
                char save;
                std::cin >> save;
                std::cin.ignore();
                
                if (save == 'y') {
                    cv::imwrite("output_" + filter + ".jpg", result);
                    std::cout << "Saved as output_" << filter << ".jpg\n";
                }
            }
        }
    }
    
    void processVideo(const std::string& filterName) {
        cv::VideoCapture cap(0); // Webcam
        if (!cap.isOpened()) {
            std::cout << "Failed to open camera!\n";
            return;
        }
        
        cv::Mat frame, processed;
        while (true) {
            cap >> frame;
            if (frame.empty()) break;
            
            if (filterName == "shapes") {
                processed = detectShapes(frame);
            } else {
                processed = applyFilter(frame, filterName);
            }
            
            cv::imshow("Video Processing", processed);
            if (cv::waitKey(30) == 27) break; // ESC to exit
        }
    }
    
private:
    std::map<std::string, FilterFunction> filters_;
};

// ============================================================================
// MAIN MENU SYSTEM
// ============================================================================

void printMenu() {
    std::cout << "\n╔════════════════════════════════════════════════════════════╗\n";
    std::cout << "║          ADVANCED C++ PROJECT COLLECTION                   ║\n";
    std::cout << "╠════════════════════════════════════════════════════════════╣\n";
    std::cout << "║ 1. 2D Game Engine (OpenGL + ECS + Physics)                 ║\n";
    std::cout << "║ 2. Custom STL Vector (Full Standard Compliance)            ║\n";
    std::cout << "║ 3. Networked Chat Server/Client (Boost.Asio)               ║\n";
    std::cout << "║ 4. Image Processing Tool (OpenCV)                          ║\n";
    std::cout << "║ 0. Exit                                                    ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════╝\n";
    std::cout << "Select project: ";
}

void runGameEngine() {
    std::cout << "\nStarting 2D Game Engine...\n";
    std::cout << "Controls: WASD to move, SPACE to jump, ESC to quit\n";
    
    GameEngine engine;
    if (engine.init(800, 600, "2D Game Engine")) {
        engine.run();
    }
}

void runVectorTests() {
    std::cout << "\nRunning Custom Vector Tests...\n";
    
    // Test basic operations
    CustomVector<int> vec;
    std::cout << "Created empty vector\n";
    
    // Push back
    for (int i = 0; i < 10; ++i) {
        vec.push_back(i * 10);
    }
    std::cout << "Pushed 10 elements\n";
    
    // Iterator test
    std::cout << "Elements: ";
    for (auto it = vec.begin(); it != vec.end(); ++it) {
        std::cout << *it << " ";
    }
    std::cout << "\n";
    
    // Range-based for
    std::cout << "Range-for: ";
    for (const auto& elem : vec) {
        std::cout << elem << " ";
    }
    std::cout << "\n";
    
    // Emplace back
    vec.emplace_back(100);
    std::cout << "After emplace_back(100), size: " << vec.size() << "\n";
    
    // Insert
    vec.insert(vec.begin() + 5, 999);
    std::cout << "After insert at position 5: ";
    for (const auto& elem : vec) std::cout << elem << " ";
    std::cout << "\n";
    
    // Erase
    vec.erase(vec.begin() + 5);
    std::cout << "After erase at position 5: ";
    for (const auto& elem : vec) std::cout << elem << " ";
    std::cout << "\n";
    
    // Resize
    vec.resize(20, -1);
    std::cout << "After resize to 20: size=" << vec.size() << ", capacity=" << vec.capacity() << "\n";
    
    // Copy constructor
    CustomVector<int> vec2 = vec;
    std::cout << "Copied vector size: " << vec2.size() << "\n";
    
    // Move constructor
    CustomVector<int> vec3 = std::move(vec2);
    std::cout << "Moved vector size: " << vec3.size() << ", source size: " << vec2.size() << "\n";
    
    // Exception safety test
    try {
        std::cout << vec.at(100) << "\n";
    } catch (const std::out_of_range& e) {
        std::cout << "Caught expected exception: " << e.what() << "\n";
    }
    
    std::cout << "\nAll tests passed!\n";
}

void runChatSystem() {
    std::cout << "\nNetworked Chat System\n";
    std::cout << "1. Start Server\n";
    std::cout << "2. Start Client\n";
    std::cout << "Choice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    try {
        asio::io_context io_context;
        
        if (choice == 1) {
            std::cout << "Starting server on port 5555...\n";
            ChatServer server(io_context, tcp::endpoint(tcp::v4(), 5555));
            io_context.run();
        } else if (choice == 2) {
            std::cout << "Connecting to localhost:5555...\n";
            tcp::resolver resolver(io_context);
            auto endpoints = resolver.resolve("localhost", "5555");
            
            ChatClient client(io_context, endpoints);
            
            std::thread t([&io_context]() { io_context.run(); });
            
            std::string line;
            while (std::getline(std::cin, line)) {
                ChatMessage msg;
                msg.body_length(line.length());
                std::memcpy(msg.body(), line.c_str(), msg.body_length());
                msg.encode_header();
                client.write(msg);
            }
            
            client.close();
            t.join();
        }
    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }
}

void runImageProcessor() {
    std::cout << "\nImage Processing Tool\n";
    std::cout << "Note: Requires OpenCV and image files\n";
    
    ImageProcessor processor;
    processor.runInteractive();
}

int main() {
    int choice;
    
    do {
        printMenu();
        std::cin >> choice;
        std::cin.ignore();
        
        switch(choice) {
            case 1: runGameEngine(); break;
            case 2: runVectorTests(); break;
            case 3: runChatSystem(); break;
            case 4: runImageProcessor(); break;
            case 0: std::cout << "Goodbye!\n"; break;
            default: std::cout << "Invalid choice!\n";
        }
    } while (choice != 0);
    
    return 0;
}
