#include <glad/glad.h>
#include <GLFW/glfw3.h>
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include <iostream>
#include <cmath>
#include <thread>
#include <chrono>
#include <vector>
#include <atomic>

const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
uniform vec2 uScreenSize;

void main() {
    // Convert pixel coordinates to [-1, 1] (with 0,0 at bottom-left)
    vec2 ndc = (aPos / uScreenSize) * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, ndc.y, 0.0, 1.0);
}
)";


const char* fragmentShaderSource = R"(
#version 330 core
uniform vec3 uColor;
out vec4 FragColor;
void main() {
    FragColor = vec4(uColor, 1.0); 
}
)";


double calcFreq(double shift){
    return 440 * pow(2, shift/12);
}

unsigned int createShaderProgram() {
    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, nullptr);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, nullptr);
    glCompileShader(fragmentShader);

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return program;
}

void drawChristmasTree(float cx, float baseY, float h, unsigned int shaderProgram,
                       float screenWidth = 800.0f, float screenHeight = 600.0f)
{
    std::vector<float> v;

    // Offsets are fractions of h, measured from the bottom center
    auto tri = [&](float x1, float y1, float x2, float y2, float x3, float y3) {
        v.insert(v.end(), { cx + x1*h, baseY + y1*h,
                            cx + x2*h, baseY + y2*h,
                            cx + x3*h, baseY + y3*h });
    };

    // Trunk: vertices 0-5
    tri(-0.06f, 0.0f,  0.06f, 0.0f,   0.06f, 0.15f);
    tri(-0.06f, 0.0f,  0.06f, 0.15f, -0.06f, 0.15f);

    // Foliage: vertices 6-14
    tri(-0.35f, 0.15f, 0.35f, 0.15f, 0.0f, 0.50f);
    tri(-0.28f, 0.35f, 0.28f, 0.35f, 0.0f, 0.68f);
    tri(-0.20f, 0.55f, 0.20f, 0.55f, 0.0f, 0.85f);

    // Gift box (red)
    int giftStart = (int)v.size() / 2;
    tri(-0.09f, 0.0f,  -0.06f, 0.0f,   -0.06f, 0.03f);
    tri(-0.09f, 0.0f,  -0.06f, 0.03f,  -0.09f, 0.03f);

    // Lid and ribbon (yellow)
    int trimStart = (int)v.size() / 2;
    // lid: slightly wider than the box
    tri(-0.095f, 0.03f,  -0.055f, 0.03f,  -0.055f, 0.04f);
    tri(-0.095f, 0.03f,  -0.055f, 0.04f,  -0.095f, 0.04f);
    // ribbon: vertical strip down the middle
    tri(-0.078f, 0.0f,   -0.072f, 0.0f,   -0.072f, 0.04f);
    tri(-0.078f, 0.0f,   -0.072f, 0.04f,  -0.078f, 0.04f);

    // Star: vertices 15-44
    auto angle  = [](int i) { return 1.5707963f + i * 0.6283185f; };
    auto radius = [](int i) { return (i % 2 == 0) ? 0.08f : 0.035f; };
    for (int i = 0; i < 10; ++i) {
        int j = i + 1;
        tri(0.0f, 0.87f,
            radius(i)*std::cos(angle(i)), 0.87f + radius(i)*std::sin(angle(i)),
            radius(j)*std::cos(angle(j)), 0.87f + radius(j)*std::sin(angle(j)));
    }

    // Ornaments (diamonds): vertex 45 onward
    const float o[][2] = { {-0.15f,0.22f}, {0.12f,0.27f}, {-0.06f,0.42f},
                           {0.08f,0.48f},  {-0.03f,0.63f} };
    const float r = 0.025f;
    for (const auto& p : o) {
        tri(p[0]-r, p[1], p[0], p[1]-r, p[0]+r, p[1]);
        tri(p[0]-r, p[1], p[0]+r, p[1], p[0], p[1]+r);
    }

    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size()*sizeof(float), v.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2*sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glUseProgram(shaderProgram);
    glUniform2f(glGetUniformLocation(shaderProgram, "uScreenSize"), screenWidth, screenHeight);
    GLint color = glGetUniformLocation(shaderProgram, "uColor");

    auto paint = [&](float red, float green, float blue, int first, int count) {
        glUniform3f(color, red, green, blue);
        glDrawArrays(GL_TRIANGLES, first, count);
    };
    paint(0.45f, 0.26f, 0.10f, 0, 6);                       // trunk
    paint(0.05f, 0.50f, 0.18f, 6, 9);                       // foliage
    paint(1.00f, 0.84f, 0.00f, 15, 30);                     // star
    paint(0.85f, 0.10f, 0.12f, 45, (int)v.size()/2 - 45);   // ornaments
    paint(0.85f, 0.10f, 0.12f, 45, giftStart - 45);             // ornaments
    paint(0.85f, 0.10f, 0.12f, giftStart, trimStart - giftStart); // box
    paint(1.00f, 0.84f, 0.00f, trimStart, (int)v.size()/2 - trimStart); // trim

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
}

// Data callback: miniaudio calls this automatically whenever the audio buffer needs more samples.
void data_callback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    // Retrieve the waveform pointer we attached to pUserData
    ma_waveform* pSineWave = static_cast<ma_waveform*>(pDevice->pUserData);
    if (pSineWave == nullptr) {
        return;
    }

    // Fill the output buffer with the next chunk of sine wave frames
    ma_waveform_read_pcm_frames(pSineWave, pOutput, frameCount, nullptr);

    (void)pInput; // Unused
}

int main() {
        // --- 1. Initialize OpenGL / GLFW ---
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW.\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 600, "Jingle Bells", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window.\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD.\n";
        return -1;
    }

    unsigned int shaderProgram = createShaderProgram();

    double key[50] = {
    7, 7, 7, 7, 7, 7, 7, 10, 3, 5, 7, 8, 8, 8, 8, 8, 7, 7, 7, 7, 5, 5, 7, 5, 10,
    7, 7, 7, 7, 7, 7, 7, 10, 3, 5, 7, 8, 8, 8, 8, 8, 7, 7, 7, -2, -2, 8, 5, 3
    };
    double lasting[50] = {
    0.4, 0.4, 0.8, 0.4, 0.4, 0.8, 0.4, 0.4, 0.4, 0.4, 1.6,
    0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.8, 0.8,
    0.4, 0.4, 0.8, 0.4, 0.4, 0.8, 0.4, 0.4, 0.4, 0.4, 1.6,
    0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 0.4, 1.6
    };
    const double AMPLITUDE  = 0.2;   // Volume (0.0 to 1.0 - keep low to protect speakers/ears)
    const ma_uint32 SAMPLE_RATE = 48000;
    const ma_uint32 CHANNELS    = 2;

    // 1. Configure and initialize the sine wave generator
    ma_waveform sineWave;
    ma_waveform_config sineWaveConfig = ma_waveform_config_init(
        ma_format_f32,          // 32-bit floating point samples
        CHANNELS,               // Stereo
        SAMPLE_RATE,            // Sample rate
        ma_waveform_type_sine,  // Wave type (sine, square, triangle, sawtooth)
        AMPLITUDE,              // Amplitude
        440.0               // Frequency in Hz
    );

    if (ma_waveform_init(&sineWaveConfig, &sineWave) != MA_SUCCESS) {
        std::cerr << "Failed to initialize waveform.\n";
        return -1;
    }

    // 2. Configure and initialize the playback device
    ma_device_config deviceConfig = ma_device_config_init(ma_device_type_playback);
    deviceConfig.playback.format   = ma_format_f32;
    deviceConfig.playback.channels = CHANNELS;
    deviceConfig.sampleRate        = SAMPLE_RATE;
    deviceConfig.dataCallback      = data_callback;
    deviceConfig.pUserData         = &sineWave; // Pass the waveform to the callback

    ma_device device;
    if (ma_device_init(nullptr, &deviceConfig, &device) != MA_SUCCESS) {
        std::cerr << "Failed to open playback device.\n";
        ma_waveform_uninit(&sineWave);
        return -1;
    }

    // 3. Start audio playback
    if (ma_device_start(&device) != MA_SUCCESS) {
        std::cerr << "Failed to start playback device.\n";
        ma_device_uninit(&device);
        ma_waveform_uninit(&sineWave);
        return -1;
    }


    std::atomic<bool> keepPlaying{true};
    std::thread musicThread([&]() {
        for (int i = 0; i < 49 && keepPlaying; i++) {
            ma_waveform_set_amplitude(&sineWave, 0.2);
            ma_waveform_set_frequency(&sineWave, calcFreq(key[i]));
            std::this_thread::sleep_for(std::chrono::duration<double>(lasting[i]));
            
            if (!keepPlaying) break;
            ma_waveform_set_amplitude(&sineWave, 0.0);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        ma_waveform_set_amplitude(&sineWave, 0.0); // Silence after song finishes
    });

    while (!glfwWindowShouldClose(window)) {
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        drawChristmasTree(400.0f, 80.0f, 450.0f, shaderProgram);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // --- 5. Clean Up ---
    keepPlaying = false;
    if (musicThread.joinable()) {
        musicThread.join();
    }

    // 4. Clean up
    ma_device_uninit(&device);
    ma_waveform_uninit(&sineWave);

    return 0;
}


//g++ src/JingleBells.cpp src/glad.c -Iinclude -lglfw3 -lopengl32 -lgdi32 -o Jingle.exe
/*
PAUSE!!!!! READ THIS IF YOU WANT TO COMPILE WITH THIS COMMAND I INSTALLED OPENGL VIA PACMAN ON MY MACHINE THUS THIS LINE WORKS
IF YOU WANT THIS TO WORK, OPEN MSYS2 MINGW64 ON YOUR MACHINE AND RUN pacman -S mingw-w64-x86_64-glfw
*/