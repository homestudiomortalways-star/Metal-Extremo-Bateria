#pragma once
#include "PluginProcessor.h"

class Visual : public juce::LookAndFeel_V4
{
public:
    Visual();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos,
                          float inicio, float fim, juce::Slider&) override;
};

class Pad : public juce::Component
{
public:
    juce::String nome;
    float brilho = 0;
    std::function<void()> aoTocar;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { if (aoTocar) aoTocar(); }
};

struct Botao
{
    juce::Slider slider;
    juce::Label rotulo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ligacao;
};

class BateriaEditor : public juce::AudioProcessorEditor,
                      public juce::FileDragAndDropTarget,
                      private juce::Timer
{
public:
    explicit BateriaEditor(BateriaProcessor&);
    ~BateriaEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray&, int x, int y) override;

private:
    void timerCallback() override;
    void escolherSample(int indice);
    void atualizarNomes();

    BateriaProcessor& processador;
    Visual visual;
    std::array<Pad, NumPecas> pads;
    std::array<int, NumPecas> vistas {};
    std::array<Botao, 10> botoes;
    std::array<juce::TextButton, 2> carregar, remover;
    std::unique_ptr<juce::FileChooser> seletor;
    juce::ComboBox mapa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ligacaoMapa;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BateriaEditor)
};
