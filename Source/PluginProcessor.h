#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class BateriaProcessor : public juce::AudioProcessor
{
public:
    BateriaProcessor();

    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Metal Bateria"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // chamadas pela interface; indice 0 = bumbo, 1 = caixa
    bool carregarSample(int indice, const juce::File&);
    void removerSample(int indice);
    juce::File arquivoSample(int indice) const;
    void tocarPad(int peca) { padPendente[(size_t) peca] = true; }

    std::array<std::atomic<int>, NumPecas> batidas {};
    juce::AudioProcessorValueTreeState params;

private:
    Motor motor;
    juce::AudioFormatManager formatos;
    std::array<std::shared_ptr<const Sample>, 2> samples, emUso;
    std::array<juce::File, 2> arquivos;
    mutable juce::SpinLock trava;
    std::array<std::atomic<bool>, NumPecas> padPendente {};

    void trocarSample(int indice, std::shared_ptr<const Sample>, const juce::File&);
    void disparar(int peca, float velocity, const Ajustes&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BateriaProcessor)
};
