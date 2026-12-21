#pragma once
// A learn gesture consumes the click, even if MIDI arrives before mouse-up.
struct LearnButton : juce::TextButton, private juce::Timer {
    using TextButton::TextButton;
    std::function<void()> onLearn;
    bool consumed=false;
    void mouseDown(const MouseEvent& e)override{
        consumed=false;
        TextButton::mouseDown(e);
        if(!onLearn)return;
        if(e.mods.isPopupMenu())timerCallback();
        else startTimer(3000);
    }
    void mouseDrag(const MouseEvent& e)override{
        if(e.getDistanceFromDragStart()>5)stopTimer();
        TextButton::mouseDrag(e);
    }
    void mouseUp(const MouseEvent& e)override{
        stopTimer();
        if(consumed)TextButton::mouseExit(e);
        TextButton::mouseUp(e);
    }
    void timerCallback()override{
        stopTimer();consumed=true;
        if(onLearn)onLearn();
    }
};
