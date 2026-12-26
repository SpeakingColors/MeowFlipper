#pragma once
#include "Views.h"

class FlipBody : public kit::Shell, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit FlipBody(FlipProcessor&); ~FlipBody() override { stopTimer(); }
    void paint(Graphics&) override; bool keyPressed(const juce::KeyPress&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return ! draggingOut; } void fileDragEnter(const juce::StringArray&, int, int) override { top->dropping = true; top->repaint(); } void fileDragExit(const juce::StringArray&) override { top->dropping = false; top->repaint(); } void filesDropped(const juce::StringArray&, int, int) override;
    void setView(int);
private:
    juce::Component::SafePointer<FlipBody> safe() { return { this }; }
    void timerCallback() override; void load(const juce::File&); void saveWav(); void layoutAll(); void toggle(const char* id); juce::RangedAudioParameter& par(const String& id) { return *p.apvts.getParameter(id); }
    template <class T> T* own(T* c) { parts.add(c); addAndMakeVisible(c); return c; } kit::Mini* knob(const char* id); kit::Drop* drop(const char* id); IconBtn* sw(const char* id, IconBtn::Icon);
    struct Text { juce::Rectangle<int> r; String t; int kind; }; std::vector<Text> texts; std::vector<juce::Rectangle<int>> boxes, rules;
    FlipProcessor& p; Feed feed; int view = 0; bool draggingOut = false; juce::OwnedArray<juce::Component> parts; std::map<String, kit::Mini*> kn; std::map<String, kit::Drop*> dr; std::map<String, IconBtn*> on;
    WaveView *top, *bot; EqView* eq; PitchView* pitch; Meters* meters; OrderChips* chips; EqMini* mini; IconBtn *back, *playB, *stop; kit::Btn *result, *sourceB, *cap, *loadB, *test, *vWave, *vEq, *vPitch, *wav, *flat; juce::Array<kit::Btn*> solos; std::unique_ptr<juce::FileChooser> chooser; double lastTick = 0, noteUntil = 0; String note; juce::Rectangle<int> infoA, infoB, timeR;
};
struct FlipBodyHolder { explicit FlipBodyHolder(FlipProcessor& p) : body(p) {} FlipBody body; };
class FlipEditor : private FlipBodyHolder, public kit::ShellEditor
{
public:
    explicit FlipEditor(FlipProcessor& p) : FlipBodyHolder(p), kit::ShellEditor(p, body) {}
};
