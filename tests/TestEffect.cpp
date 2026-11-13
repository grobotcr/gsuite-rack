#include <juce_audio_utils/juce_audio_utils.h>
class TestEffect final : public juce::AudioProcessor
{
public:
    TestEffect() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::mono(), true)
                                                  .withOutput("Output", juce::AudioChannelSet::mono(), true))
    {
        addParameter(gain = new juce::AudioParameterFloat(juce::ParameterID("gain", 1), "Gain", 0.0f, 1.0f, 0.5f));
    }
    const juce::String getName() const override { return "GSUITE Test Effect"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& b) const override
    {
        return b.getMainInputChannelSet() == b.getMainOutputChannelSet()
            && (b.getMainInputChannelSet() == juce::AudioChannelSet::mono()
                || b.getMainInputChannelSet() == juce::AudioChannelSet::stereo());
    }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.applyGain(gain->get()); }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override
    {
       #if JUCE_MAC
        // A fixed-size native VST3 editor, independent of JUCE's generic
        // parameter widgets inside the plugin binary.
        struct Editor final : juce::AudioProcessorEditor
        {
            explicit Editor(TestEffect& effect) : juce::AudioProcessorEditor(effect) { setSize(1300, 900); }
            void paint(juce::Graphics& g) override
            {
                g.fillAll(juce::Colours::darkslategrey);
                g.setColour(juce::Colours::orange);
                g.fillRect(getLocalBounds().reduced(8).removeFromRight(40));
            }
        };
        return new Editor(*this);
       #else
        return new juce::GenericAudioProcessorEditor(*this);
       #endif
    }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& m) override { m.setSize(sizeof(float)); const float v = gain->get(); memcpy(m.getData(), &v, sizeof(v)); }
    void setStateInformation(const void* d, int n) override { if(n == sizeof(float)) { float v; memcpy(&v, d, sizeof(v)); *gain = v; } }
private:
    juce::AudioParameterFloat* gain = nullptr;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TestEffect(); }