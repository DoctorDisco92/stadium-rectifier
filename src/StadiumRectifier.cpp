// Stadium Rectifier - high-gain stadium-rock guitar effect by Homebrew
//
// Signal flow (mono amp, stereo effects):
//   in -> tight low cut -> noise gate -> compressor -> 900 Hz push
//      -> 4x oversampled triple gain stage -> tone stack -> speaker cab
//      -> chorus (stereo) -> echo -> reverb -> output level
#include "mpc_plugin.h"
#include "dsp/biquad.h"
#include "dsp/delay_line.h"
#include <cmath>
#include "tuner.h"

using mpc::dsp::Biquad;
using mpc::dsp::BiquadCoeffs;
using mpc::dsp::DelayLine;

namespace {
// Parameter order is permanent once projects use the plugin.
enum { kOutput, kGain, kTight, kComp, kGate, kBass, kMid, kTreble,
       kChorus, kEcho, kEchoTime, kReverb, kCab,
       kDelayMode, kRepeats, kMod, kTuner, kNote, kCents, kStrobe, kNumParams };
constexpr float kTwoPi = 6.28318530718f;
inline float dbToLin(float db) { return std::pow(10.0f, db * 0.05f); }
// Cheap saturator (no transcendental functions per sample).
inline float sat(float x) { return x / std::sqrt(1.0f + x * x); }

struct Comb {
    DelayLine d; int len = 1; float lp = 0.0f;
    float process(float x) {
        const float y = d.readInt(len);
        lp += 0.45f * (y - lp);
        d.write(x + 0.76f * lp);
        return y;
    }
};
} // namespace

class StadiumRectifier : public mpc::Plugin {
public:
    StadiumRectifier() : mpc::Plugin(makeInfo()) {
        addParam(mpc::floatParam("output", "Output", -24.0f, 12.0f, -6.0f, "dB", 1));
        addParam(mpc::floatParam("gain", "Gain", 0.0f, 100.0f, 70.0f, "%", 0));
        addParam(mpc::logParam("tight", "Tight", 60.0f, 300.0f, 120.0f, "Hz", 0));
        addParam(mpc::floatParam("comp", "Comp", 0.0f, 100.0f, 60.0f, "%", 0));
        addParam(mpc::floatParam("gate", "Gate", -80.0f, -30.0f, -55.0f, "dB", 0));
        addParam(mpc::floatParam("bass", "Bass", -12.0f, 12.0f, 3.0f, "dB", 1));
        addParam(mpc::floatParam("mid", "Mid", -12.0f, 12.0f, -3.0f, "dB", 1));
        addParam(mpc::floatParam("treble", "Treble", -12.0f, 12.0f, 2.0f, "dB", 1));
        addParam(mpc::floatParam("chorus", "Chorus", 0.0f, 100.0f, 45.0f, "%", 0));
        addParam(mpc::floatParam("echo", "Echo", 0.0f, 100.0f, 18.0f, "%", 0));
        addParam(mpc::floatParam("echotime", "Echo Time", 50.0f, 800.0f, 360.0f, "ms", 0));
        addParam(mpc::floatParam("reverb", "Reverb", 0.0f, 100.0f, 15.0f, "%", 0));
        addParam(mpc::boolParam("cab", "Cab", true));
        addParam(mpc::choiceParam("dlymode", "Delay Mode", {"Classic", "Halo"}, 0));
        addParam(mpc::floatParam("repeats", "Repeats", 0.0f, 85.0f, 35.0f, "%", 0));
        addParam(mpc::floatParam("mod", "Mod", 0.0f, 100.0f, 40.0f, "%", 0));
        addParam(mpc::boolParam("tuner", "Tuner", false));
        // Readouts written by the tuner, not meant to be edited.
        mpc::Param note = mpc::intParam("note", "Note", -1, 127, -1);
        mpc::Param cents = mpc::floatParam("cents", "Cents", -50.0f, 50.0f, 0.0f, "ct", 1);
        mpc::Param strobe = mpc::floatParam("strobe", "Strobe", 0.0f, 1.0f, 0.0f);
        note.automatable = cents.automatable = strobe.automatable = false;
        addParam(note); addParam(cents); addParam(strobe);
        //                     out   gain tight comp gate  bass  mid  treb  cho echo time rev cab
        addProgram("Stadium", {-6,   70,  120,  60,  -55,  3,   -3,   2,    45, 18,  360, 15, 1, 0, 35, 40, 0});
        addProgram("Recto Chug", {-7, 90, 140,  30,  -48,  6,   -7,   4,    0,  0,   360, 6,  1, 0, 35, 40, 0});
        addProgram("Arena Lead", {-7, 82, 110,  70,  -58,  1,    3,   1,    35, 32,  420, 24, 1, 0, 35, 40, 0});
        addProgram("80s Clean", {-3,  12, 100,  75,  -70,  1,   -2,   4,    70, 20,  380, 28, 1, 0, 35, 40, 0});
        addProgram("Halo Lead", {-7, 75, 115, 65, -58, 2, 1, 2, 25, 30, 500, 16, 1, 1, 40, 45, 0});
    }

    bool formatValue(int index, float v, std::string& out) override {
        if (index != kNote) return false;
        static const char* names[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const int n = (int)std::lround(v);
        out = n < 0 ? "--" : std::string(names[n % 12]) + std::to_string(n / 12 - 1);
        return true;
    }

    void prepare(double sr, int) override {
        sr_ = (float)sr;
        chorusL_.prepare((int)(0.04 * sr));
        chorusR_.prepare((int)(0.04 * sr));
        echo_.prepare((int)(0.85 * sr));
        echo2_.prepare((int)(0.85 * sr));
        static const float ms[4] = {29.7f, 37.1f, 41.1f, 43.7f};
        for (int i = 0; i < 4; ++i) {
            comb_[i].len = (int)(ms[i] * 0.001f * sr_);
            comb_[i].d.prepare(comb_[i].len + 4);
        }
        reset();
    }

    void reset() override {
        chorusL_.reset(); chorusR_.reset(); echo_.reset(); echo2_.reset();
        lowA_ = lowB_ = echoLp2_ = wow_ = 0.0f;
        tuner_.reset(sr_);
        for (Comb& c : comb_) { c.d.reset(); c.lp = 0.0f; }
        Biquad* all[] = {&tight_, &push_, &up1_, &up2_, &down1_, &down2_, &inter1_, &inter2_,
                         &bass_, &mid_, &treble_, &cabHp_, &cabThump_, &cabBite_, &cabLp1_, &cabLp2_};
        for (Biquad* b : all) b->reset();
        env_ = 0.0f; gateGain_ = 0.0f; hold_ = 0; phase_ = 0.0f; echoLp_ = 0.0f;
        echoDelay_ = get(kEchoTime) * 0.001f * sr_;
        out_ = dbToLin(get(kOutput));
    }

    void process(mpc::ProcessContext& ctx) override {
        const float os = sr_ * 4.0f;
        const float gain = get(kGain) * 0.01f;
        const float comp = get(kComp) * 0.01f;
        const float gateOn = dbToLin(get(kGate));
        const float chorus = get(kChorus) * 0.01f;
        const float echo = get(kEcho) * 0.01f;
        const float reverb = get(kReverb) * 0.01f;
        const bool cab = getBool(kCab);
        const float outTarget = dbToLin(get(kOutput));
        const float timeTarget = get(kEchoTime) * 0.001f * sr_;
        const float drive1 = 1.5f + 30.0f * gain * gain;
        const float drive2 = 1.0f + 7.0f * gain;
        const float drive3 = 1.0f + 2.5f * gain;

        tight_.setCoeffs(BiquadCoeffs::highpass(sr_, get(kTight)));
        push_.setCoeffs(BiquadCoeffs::peak(sr_, 900.0f, 0.7f, 8.0f));
        const BiquadCoeffs aa = BiquadCoeffs::lowpass(os, 15000.0f);
        up1_.setCoeffs(aa); up2_.setCoeffs(aa); down1_.setCoeffs(aa); down2_.setCoeffs(aa);
        inter1_.setCoeffs(BiquadCoeffs::highpass(os, 150.0f));
        inter2_.setCoeffs(BiquadCoeffs::lowpass(os, 7000.0f));
        bass_.setCoeffs(BiquadCoeffs::lowShelf(sr_, 140.0f, 0.707f, get(kBass)));
        mid_.setCoeffs(BiquadCoeffs::peak(sr_, 550.0f, 0.8f, get(kMid)));
        treble_.setCoeffs(BiquadCoeffs::highShelf(sr_, 2800.0f, 0.707f, get(kTreble)));
        cabHp_.setCoeffs(BiquadCoeffs::highpass(sr_, 75.0f, 0.9f));
        cabThump_.setCoeffs(BiquadCoeffs::peak(sr_, 120.0f, 1.2f, 3.0f));
        cabBite_.setCoeffs(BiquadCoeffs::peak(sr_, 2500.0f, 1.1f, 4.0f));
        cabLp1_.setCoeffs(BiquadCoeffs::lowpass(sr_, 5000.0f, 0.54f));
        cabLp2_.setCoeffs(BiquadCoeffs::lowpass(sr_, 5000.0f, 1.3f));

        const bool halo = getInt(kDelayMode) == 1;
        const float fb = get(kRepeats) * 0.01f;
        const float mod = get(kMod) * 0.01f;
        const bool tuning = getBool(kTuner);

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.inputs[1];
        float* outL = ctx.outputs[0];
        float* outR = ctx.outputs[1];

        for (int n = 0; n < ctx.numFrames; ++n) {
            const float in = 0.5f * (inL[n] + inR[n]);
            if (tuning) {                       // tuner mutes the output
                if (tuner_.process(in)) publishTuner();
                outL[n] = outR[n] = 0.0f;
                continue;
            }
            float x = tight_.process(in);

            // Gate and compressor share one envelope follower.
            const float level = std::fabs(x);
            env_ += (level > env_ ? 0.02f : 0.0008f) * (level - env_);
            if (env_ > gateOn) hold_ = (int)(0.06f * sr_);
            else if (hold_ > 0) --hold_;
            const bool open = env_ > gateOn || hold_ > 0;
            gateGain_ += (open ? 0.02f : 0.0015f) * ((open ? 1.0f : 0.0f) - gateGain_);
            const float squash = std::sqrt(0.1f / (env_ + 0.01f));
            x *= (1.0f + comp * (squash - 1.0f));
            x = push_.process(x);

            // Zero-stuffed 4x oversampling around three cascaded clipping stages.
            float y = 0.0f;
            for (int k = 0; k < 4; ++k) {
                float u = up2_.process(up1_.process(k == 0 ? 4.0f * x : 0.0f));
                u = sat(u * drive1 + 0.15f) - 0.1483f;       // slightly asymmetric first stage
                u = sat(inter1_.process(u) * drive2);
                u = sat(inter2_.process(u) * drive3);
                y = down2_.process(down1_.process(u));
            }
            y = treble_.process(mid_.process(bass_.process(y)));
            if (cab)
                y = cabLp2_.process(cabLp1_.process(cabBite_.process(cabThump_.process(cabHp_.process(y)))));
            y *= 0.5f * gateGain_;   // gate after the gain stages kills the hiss

            // Stereo chorus: two delays swept in opposite directions.
            phase_ += 0.6f / sr_;
            if (phase_ >= 1.0f) phase_ -= 1.0f;
            const float tri = 4.0f * std::fabs(phase_ - 0.5f) - 1.0f;
            chorusL_.write(y); chorusR_.write(y);
            float l = y + chorus * 0.8f * chorusL_.readLinear((0.012f + 0.004f * tri) * sr_);
            float r = y + chorus * 0.8f * chorusR_.readLinear((0.012f - 0.004f * tri) * sr_);
            const float comp2 = 1.0f / (1.0f + 0.5f * chorus);
            l *= comp2; r *= comp2;

            // Echo (time changes glide to avoid clicks).
            echoDelay_ += 0.0005f * (timeTarget - echoDelay_);
            if (!halo) {
                const float tap = echo_.readLinear(echoDelay_);
                echoLp_ += 0.4f * (tap - echoLp_);
                echo_.write(y + fb * echoLp_);
                l += echo * echoLp_; r += echo * echoLp_;
            } else {
                // Halo-style: two tape-like echoes (quarter on the left, dotted
                // eighth on the right) with wobble, filtering and soft saturation.
                wow_ += 0.7f / sr_;
                if (wow_ >= 1.0f) wow_ -= 1.0f;
                const float w = 4.0f * std::fabs(wow_ - 0.5f) - 1.0f;
                const float soft = w * (1.5f - 0.5f * w * w);
                const float depth = mod * 0.0025f * sr_;
                const float t1 = echo_.readLinear(echoDelay_ + depth * (1.0f + soft));
                const float t2 = echo2_.readLinear(0.75f * echoDelay_ + depth * (1.0f - soft));
                echoLp_ += 0.38f * (t1 - echoLp_);      // darken
                echoLp2_ += 0.38f * (t2 - echoLp2_);
                lowA_ += 0.03f * (echoLp_ - lowA_);     // thin out the lows
                lowB_ += 0.03f * (echoLp2_ - lowB_);
                const float e1 = echoLp_ - lowA_, e2 = echoLp2_ - lowB_;
                echo_.write(sat(y * 0.9f + fb * (0.8f * e1 + 0.2f * e2)));
                echo2_.write(sat(y * 0.9f + fb * (0.8f * e2 + 0.2f * e1)));
                l += echo * 1.3f * (e1 + 0.35f * e2);
                r += echo * 1.3f * (e2 + 0.35f * e1);
            }

            // Small four-comb reverb, decorrelated between the two sides.
            const float a = comb_[0].process(y), b = comb_[1].process(y);
            const float c = comb_[2].process(y), d = comb_[3].process(y);
            l += reverb * 0.35f * (a - b + c - d);
            r += reverb * 0.35f * (a + b - c - d);

            out_ += 0.002f * (outTarget - out_);
            outL[n] = mpc::clamp(l * out_, -1.0f, 1.0f);
            outR[n] = mpc::clamp(r * out_, -1.0f, 1.0f);
        }
    }

private:
    void publishTuner() {
        set(kNote, (float)tuner_.note);
        set(kCents, tuner_.cents);
        set(kStrobe, tuner_.strobe);
        notifyHostParameterChanged(kNote);
        notifyHostParameterChanged(kCents);
        notifyHostParameterChanged(kStrobe);
    }
    DelayLine echo2_;
    float echoLp2_ = 0.0f, lowA_ = 0.0f, lowB_ = 0.0f, wow_ = 0.0f;
    StrobeTuner tuner_;
    static mpc::PluginInfo makeInfo() {
        mpc::PluginInfo i;
        i.name = "Stadium Rectifier";
        i.vendor = "Homebrew";
        i.uniqueId = MPC_FOURCC('H','T','L','W');
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        return i;
    }
    float sr_ = 44100.0f;
    Biquad tight_, push_, up1_, up2_, down1_, down2_, inter1_, inter2_;
    Biquad bass_, mid_, treble_, cabHp_, cabThump_, cabBite_, cabLp1_, cabLp2_;
    DelayLine chorusL_, chorusR_, echo_;
    Comb comb_[4];
    float env_ = 0.0f, gateGain_ = 0.0f, phase_ = 0.0f, echoLp_ = 0.0f, echoDelay_ = 1.0f, out_ = 0.5f;
    int hold_ = 0;
};

MPC_PLUGIN_ENTRY(StadiumRectifier)
