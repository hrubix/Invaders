#include "plugin.hpp"
#include <cmath>
#include <cstdlib>
#include <vector>
#include <algorithm>

// --- CUSTOM HARDWARE COMPONENTS ---
struct CustomKnob : SvgKnob {
    CustomKnob() {
        minAngle = -0.83 * M_PI;
        maxAngle = 0.83 * M_PI;
        setSvg(APP->window->loadSvg(asset::plugin(pluginInstance, "res/CustomKnob.svg")));
        snap = false;
    }
};

struct SquareRGB : ModuleLightWidget {
    SquareRGB() {
        addBaseColor(color::RED);
        addBaseColor(color::GREEN);
        addBaseColor(color::BLUE);
        box.size = mm2px(Vec(2.0, 2.0));
        bgColor = nvgRGBA(0x33, 0x33, 0x33, 0xff); 
        borderColor = nvgRGBA(0, 0, 0, 0x35); 
    }

    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
        nvgFillColor(args.vg, bgColor);
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, borderColor);
        nvgStrokeWidth(args.vg, 0.5);
        nvgStroke(args.vg);
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer == 1 && module) {
            float r = module->lights[firstLightId + 0].getBrightness();
            float g = module->lights[firstLightId + 1].getBrightness();
            float b = module->lights[firstLightId + 2].getBrightness();
            
            if (r + g + b > 0.001f) {
                nvgGlobalCompositeOperation(args.vg, NVG_LIGHTER);
                float bloomSize = 0.8f; 
                
                // Bloom layer
                nvgBeginPath(args.vg);
                nvgRect(args.vg, -bloomSize, -bloomSize, box.size.x + (bloomSize * 2), box.size.y + (bloomSize * 2));
                nvgFillColor(args.vg, nvgRGBAf(r * 0.2f, g * 0.2f, b * 0.2f, 0.4f)); 
                nvgFill(args.vg);
                
                // Core layer 
                nvgBeginPath(args.vg);
                nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
                nvgFillColor(args.vg, nvgRGBAf(r, g, b, 1.0f));
                nvgFill(args.vg);
            }
        }
    }
    void drawLight(const DrawArgs& args) override {}
};

// --- BITMAPS ---
const uint16_t Squid_v1[8] = {0b0001100000000000, 0b0011110000000000, 0b0111111000000000, 0b1101101100000000, 0b1111111100000000, 0b0010010000000000, 0b0101101000000000, 0b1010010100000000};
const uint16_t Squid_v2[8] = {0b0001100000000000, 0b0011110000000000, 0b0111111000000000, 0b1101101100000000, 0b1111111100000000, 0b0101101000000000, 0b1000000100000000, 0b0100001000000000};
const uint16_t Octopus_v1[8] = {0b0000111100000000, 0b0111111111100000, 0b1111111111110000, 0b1110011001110000, 0b1111111111110000, 0b0001100110000000, 0b0011011011000000, 0b1100000000110000};
const uint16_t Octopus_v2[8] = {0b0000111100000000, 0b0111111111100000, 0b1111111111110000, 0b1110011001110000, 0b1111111111110000, 0b0011100111000000, 0b0110011001100000, 0b0011000011000000};
const uint16_t Crab_v1[8] = {0b0010000010000000, 0b0001000100000000, 0b0011111110000000, 0b0110111011000000, 0b1111111111100000, 0b1011111110100000, 0b1010000010100000, 0b0001101100000000};
const uint16_t Crab_v2[8] = {0b0010000010000000, 0b1001000100100000, 0b1011111110100000, 0b1110111011100000, 0b1111111111100000, 0b0111111111000000, 0b0010000010000000, 0b0100000001000000};
const uint16_t Cuttlefish_v1[8] = {0, 0b0001100000000000, 0b0011110000000000, 0b0101101000000000, 0b0011110000000000, 0b0001100000000000, 0b0010010000000000, 0};
const uint16_t Cuttlefish_v2[8] = {0b0011110000000000, 0b0111111000000000, 0b1101101100000000, 0b1111111100000000, 0b0110011000000000, 0b0011110000000000, 0b0100001000000000, 0b0010010000000000};

// --- HELPERS ---
void hsvToRgb(float h, float s, float v, float &r, float &g, float &b) {
    float h_deg = (h / 255.f) * 360.f;
    float s_norm = s / 255.f;
    float v_norm = v / 255.f;
    int hi = (int)(std::fmod(h_deg / 60.0f, 6.0f));
    float f = (h_deg / 60.0f) - hi;
    float p = v_norm * (1.0f - s_norm);
    float q = v_norm * (1.0f - s_norm * f);
    float t = v_norm * (1.0f - s_norm * (1.0f - f));
    switch (hi) {
        case 0: r = v_norm; g = t; b = p; break;
        case 1: r = q; g = v_norm; b = p; break;
        case 2: r = p; g = v_norm; b = t; break;
        case 3: r = p; g = q; b = v_norm; break;
        case 4: r = t; g = p; b = v_norm; break;
        case 5: r = v_norm; g = p; b = q; break;
        default: r = 0; g = 0; b = 0; break;
    }
}

// --- MODULE ---
struct Invaders : Module {
    enum ParamId { BRIGHTNESS_PARAM, COLOR_PARAM, PARAMS_LEN };
    enum InputId { IN1_INPUT, IN2_INPUT, IN3_INPUT, IN4_INPUT, INPUTS_LEN };
    enum LightId { LED_MATRIX_LIGHT = 0, LIGHTS_LEN = 160 * 3 };

    float timeAccumulator = 0.f;
    dsp::SchmittTrigger gates[4];

    // Screen State
    float ledR[160] = {0.f}, ledG[160] = {0.f}, ledB[160] = {0.f};
    uint32_t rng = 1;
    uint32_t nextRng() { rng ^= (rng << 13); rng ^= (rng >> 17); rng ^= (rng << 5); return rng; }

    // Invaders Logic State
    struct SpriteInst { int16_t x; uint8_t inv; uint8_t w; uint32_t hitUntilFrame; };
    std::vector<SpriteInst> sprites;
    bool invPhase = false;
    int8_t invDir = 1;
    uint16_t g1PulseCount = 0;
    int16_t invY = 0;
    int8_t invVDir = 1;
    uint32_t frameCount = 0;
    
    // Smooth Gate Effects tracking
    float gate4TrackLeftPx = 0.f;
    int gate3FlashFrames = 0;

    struct LaserInst { bool active; int8_t x; float yTop; float r, g, b; };
    LaserInst laser = { false, 0, 0, 0, 0, 0 };

    Invaders() {
        config(PARAMS_LEN, INPUTS_LEN, 0, LIGHTS_LEN);
        
        // Defaults to 0.5 (straight up vertically on the panel)
        configParam(BRIGHTNESS_PARAM, 0.f, 1.f, 0.5f, "Brightness & Overdrive");
        configParam(COLOR_PARAM, 0.f, 255.f, 0.f, "Color/Hue");
    }

    void setPix(int x, int y, float r, float g, float b) {
        if (x >= 0 && x < 10 && y >= 0 && y < 16) {
            int idx = y * 10 + x;
            ledR[idx] = r; ledG[idx] = g; ledB[idx] = b;
        }
    }

    void process(const ProcessArgs& args) override {
        timeAccumulator += args.sampleTime;
        
        // Read physical knob [0.0 -> 1.0]
        float rawBrightness = params[BRIGHTNESS_PARAM].getValue();
        
        // Remap knob to new scale: 0.0 hardware maps to 0.5 logical. 
        // This makes the 0.0->1.0 physical range cover the 0.5->1.0 mathematical range.
        float effectiveKnob = 0.5f + (rawBrightness * 0.5f);

        // Check if Gate 4 (Zoom) is active so we can isolate it
        bool zoomActive = inputs[IN4_INPUT].getVoltage() >= 1.0f;

        // --- 100Hz FRAMERATE TICK ---
        if (timeAccumulator >= 0.01f) {
            timeAccumulator -= 0.01f;
            frameCount++;

            // Process SchmittTriggers even if we ignore them, so they don't get stuck
            bool fireLaserTrigger = gates[1].process(inputs[IN2_INPUT].getVoltage());
            bool flashTrigger = gates[2].process(inputs[IN3_INPUT].getVoltage());

            // If Zoom is active, instantly turn off Laser and Flash effects
            if (zoomActive) {
                laser.active = false;
                gate3FlashFrames = 0;
            }

            // --- DYNAMIC CRT PHOSPHOR DECAY ---
            // Base decay from our mapped effective knob
            float decay = 0.88f; 
            decay += (effectiveKnob - 0.5f) * 0.16f; // Smoothly scales up to 0.96f
            
            // Override heavy decay for clean FX drawing
            if (zoomActive) {
                decay = 0.25f;
            } else if (inputs[IN2_INPUT].getVoltage() >= 1.0f || laser.active) {
                decay = 0.25f; 
            }
            if (gate3FlashFrames > 0) {
                decay = 0.1f;
            }

            for(int i=0; i<160; i++) {
                ledR[i] *= decay; ledG[i] *= decay; ledB[i] *= decay;
                if (ledR[i] < 0.001f) ledR[i] = 0.f;
                if (ledG[i] < 0.001f) ledG[i] = 0.f;
                if (ledB[i] < 0.001f) ledB[i] = 0.f;
            }

            float hue = params[COLOR_PARAM].getValue();

            // --- INVADERS ENGINE ---
            const int SPAWN_BUFFER = 18;
            const int SPR_GAP = 3;
            const size_t MAX_SPRITES = 12;

            if (gates[0].process(inputs[IN1_INPUT].getVoltage())) {
                invPhase = !invPhase; g1PulseCount++;
                for(auto &s : sprites) s.x += invDir;
                if (g1PulseCount >= 64) {
                    g1PulseCount = 0; invDir = -invDir;
                    invY += invVDir; 
                    if (invY >= 5 || invY <= 0) invVDir = -invVDir;
                }
            }

            // GATE 2: FIRE LASER (Disabled if Zooming)
            if (!zoomActive) {
                if (fireLaserTrigger) {
                    laser.active = true; 
                    laser.x = nextRng() % 10; 
                    laser.yTop = 15;
                    
                    float sumR = 0.f, sumG = 0.f, sumB = 0.f;
                    int activePixels = 0;
                    
                    for(int i = 0; i < 160; i++) {
                        if (ledR[i] > 0.05f || ledG[i] > 0.05f || ledB[i] > 0.05f) {
                            sumR += ledR[i]; sumG += ledG[i]; sumB += ledB[i];
                            activePixels++;
                        }
                    }
                    
                    if (activePixels > 0) {
                        laser.r = sumR / activePixels; laser.g = sumG / activePixels; laser.b = sumB / activePixels;
                        float maxC = std::max(laser.r, std::max(laser.g, laser.b));
                        if (maxC > 0.001f) {
                            laser.r /= maxC; laser.g /= maxC; laser.b /= maxC;
                        }
                    } else {
                        hsvToRgb(hue, 255.f, 255.f, laser.r, laser.g, laser.b);
                    }
                }

                if (laser.active) {
                    laser.yTop -= 0.5f;
                    if (laser.yTop < -1) laser.active = false;
                }
            }

            if (sprites.empty()) {
                SpriteInst s; s.inv = nextRng()%4; s.w = (s.inv==0)?8:(s.inv==1)?12:(s.inv==2)?11:8;
                s.x = 0; s.hitUntilFrame = 0; sprites.push_back(s);
            }
            while (sprites.size() < MAX_SPRITES && sprites.front().x > -SPAWN_BUFFER) {
                SpriteInst s; s.inv = nextRng()%4; s.w = (s.inv==0)?8:(s.inv==1)?12:(s.inv==2)?11:8;
                s.x = sprites.front().x - s.w - SPR_GAP; s.hitUntilFrame = 0;
                sprites.insert(sprites.begin(), s);
            }
            while (sprites.size() < MAX_SPRITES && (sprites.back().x + sprites.back().w) < (10 + SPAWN_BUFFER)) {
                SpriteInst s; s.inv = nextRng()%4; s.w = (s.inv==0)?8:(s.inv==1)?12:(s.inv==2)?11:8;
                s.x = sprites.back().x + sprites.back().w + SPR_GAP; s.hitUntilFrame = 0;
                sprites.push_back(s);
            }

            // Draw Sprites
            for (auto &s : sprites) {
                const uint16_t* f = invPhase ? 
                    (s.inv==0?Squid_v2:(s.inv==1?Octopus_v2:(s.inv==2?Crab_v2:Cuttlefish_v2))) :
                    (s.inv==0?Squid_v1:(s.inv==1?Octopus_v1:(s.inv==2?Crab_v1:Cuttlefish_v1)));
                
                float r, g, b; 
                hsvToRgb(hue + (s.inv * 32), (frameCount < s.hitUntilFrame) ? 40 : 255, 255, r, g, b);
                
                for (int ry = 0; ry < 8; ry++) {
                    uint16_t row = f[ry];
                    for (int rx = 0; rx < s.w; rx++) {
                        if (row & (1u << (15 - rx))) {
                            int px = s.x + rx, py = invY + ry;
                            setPix(px, py, r, g, b);
                            if (laser.active && px == laser.x && (int)laser.yTop == py) {
                                s.hitUntilFrame = frameCount + 18; laser.active = false;
                            }
                        }
                    }
                }
            }
            if(laser.active) setPix(laser.x, (int)laser.yTop, laser.r, laser.g, laser.b);

            // --- POST-PROCESSING: Gate 3 (Snappy Flash, Disabled if Zooming) ---
            if (!zoomActive) {
                if (flashTrigger) {
                    gate3FlashFrames = 8;
                }

                if (gate3FlashFrames > 0) {
                    gate3FlashFrames--;
                    float avgR = 0.85f, avgG = 0.85f, avgB = 0.85f;

                    for (int i = 0; i < 160; i++) {
                        if (ledR[i] > 0.4f || ledG[i] > 0.4f || ledB[i] > 0.4f) {
                            ledR[i] = 1.0f - ledR[i]; ledG[i] = 1.0f - ledG[i]; ledB[i] = 1.0f - ledB[i];
                        }
                        ledR[i] += (avgR - ledR[i]) * 0.35f;
                        ledG[i] += (avgG - ledG[i]) * 0.35f;
                        ledB[i] += (avgB - ledB[i]) * 0.35f;
                    }
                }
            }

            // --- POST-PROCESSING: Gate 4 (Camera Zoom & Track) ---
            if (zoomActive) {
                float srcR[160], srcG[160], srcB[160];
                int sumX = 0, count = 0;
                
                for (int i = 0; i < 160; i++) {
                    srcR[i] = ledR[i]; srcG[i] = ledG[i]; srcB[i] = ledB[i];
                    if (srcR[i] > 0.1f || srcG[i] > 0.1f || srcB[i] > 0.1f) {
                        sumX += (i % 10);
                        count++;
                    }
                    ledR[i] = ledG[i] = ledB[i] = 0.f; // Clear for redrawing
                }
                
                int centerX = (count > 0) ? (sumX / count) : 5;
                int desiredLeft = centerX - 2;
                if (desiredLeft < 0) desiredLeft = 0;
                if (desiredLeft > 5) desiredLeft = 5;
                
                gate4TrackLeftPx += (desiredLeft - gate4TrackLeftPx) * 0.25f;
                
                for (int y = 0; y < 16; y++) {
                    for (int x = 0; x < 10; x++) {
                        int sx = (int)gate4TrackLeftPx + (x >> 1);
                        int sy = invY + (y >> 1); 
                        if (sx >= 0 && sx < 10 && sy >= 0 && sy < 16) {
                            int srcIdx = sy * 10 + sx;
                            int dstIdx = y * 10 + x;
                            ledR[dstIdx] = srcR[srcIdx];
                            ledG[dstIdx] = srcG[srcIdx];
                            ledB[dstIdx] = srcB[srcIdx];
                        }
                    }
                }
            }
        }

        // --- RENDER TO SCREEN WITH CONTRAST OVERDRIVE ---
        // New calculation perfectly maps the full physical knob to the top half of the math
        float masterBrightness = effectiveKnob * effectiveKnob;
        
        // Add extreme high contrast flare when effective knob pushes past old 75%
        if (effectiveKnob > 0.75f) {
            float overdrive = (effectiveKnob - 0.75f) * 4.0f; // Scale 0.0 to 1.0
            masterBrightness += overdrive * 1.5f; // Pushes brightness way past 1.0
        }

        for (int i = 0; i < 160; i++) {
            lights[i*3+0].setBrightness(ledR[i] * masterBrightness);
            lights[i*3+1].setBrightness(ledG[i] * masterBrightness);
            lights[i*3+2].setBrightness(ledB[i] * masterBrightness);
        }
    }
};

struct InvadersWidget : ModuleWidget {
    InvadersWidget(Invaders* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/Invaders.svg")));
        
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

        addParam(createParamCentered<CustomKnob>(mm2px(Vec(7.62, 17)), module, Invaders::BRIGHTNESS_PARAM));
        addParam(createParamCentered<CustomKnob>(mm2px(Vec(22.86, 17)), module, Invaders::COLOR_PARAM));

        for (int row = 0; row < 16; row++) {
            for (int col = 0; col < 10; col++) {
                addChild(createLightCentered<SquareRGB>(mm2px(Vec(3.99 + (col * 2.5), 25.0 + (row * 4.0))), module, (row * 10 + col) * 3));
            }
        }

        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.62, 98)), module, Invaders::IN1_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.86, 98)), module, Invaders::IN2_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.62, 113)), module, Invaders::IN3_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.86, 113)), module, Invaders::IN4_INPUT));
    }
};

Model* modelInvaders = createModel<Invaders, InvadersWidget>("Invaders");