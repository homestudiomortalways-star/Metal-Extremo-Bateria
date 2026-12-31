#include "PluginEditor.h"

namespace
{
const juce::Colour fundo { 0xff0d0d0f }, painel { 0xff19191d }, sangue { 0xffb3121b }, osso { 0xffd9d4c7 };
}

Visual::Visual()
{
    setColour(juce::Slider::textBoxTextColourId, osso);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, osso);
    setColour(juce::TextButton::buttonColourId, painel);
    setColour(juce::TextButton::textColourOffId, osso);
}

void Visual::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                              float inicio, float fim, juce::Slider&)
{
    const auto area = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(6.0f);
    const float raio = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angulo = inicio + pos * (fim - inicio);

    g.setColour(painel);
    g.fillEllipse(c.x - raio, c.y - raio, raio * 2, raio * 2);

    juce::Path trilho, valor;
    trilho.addCentredArc(c.x, c.y, raio, raio, 0, inicio, fim, true);
    valor.addCentredArc(c.x, c.y, raio, raio, 0, inicio, angulo, true);
    g.setColour(juce::Colours::darkgrey.darker());
    g.strokePath(trilho, juce::PathStrokeType(3.5f));
    g.setColour(sangue);
    g.strokePath(valor, juce::PathStrokeType(3.5f));

    g.setColour(osso);
    g.drawLine({ c, c.getPointOnCircumference(raio * 0.75f, angulo) }, 2.5f);
}

void Pad::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced(3.0f);
    g.setColour(painel.interpolatedWith(sangue, brilho));
    g.fillRoundedRectangle(area, 8.0f);
    g.setColour(sangue);
    g.drawRoundedRectangle(area, 8.0f, 1.5f);
    g.setColour(osso);
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawFittedText(nome, getLocalBounds().reduced(8), juce::Justification::centred, 3);
}

BateriaEditor::BateriaEditor(BateriaProcessor& p) : AudioProcessorEditor(p), processador(p)
{
    setLookAndFeel(&visual);

    for (int i = 0; i < NumPecas; ++i)
    {
        pads[(size_t) i].aoTocar = [this, i] { processador.tocarPad(i); };
        vistas[(size_t) i] = processador.batidas[(size_t) i].load();
        addAndMakeVisible(pads[(size_t) i]);
    }

    const char* ids[] = { "geral", "bumbo", "caixa", "tons", "pratos", "clique", "bumboHz", "caixaHz", "drive", "vel" };
    const char* nomes[] = { "Geral dB", "Bumbo dB", "Caixa dB", "Tons dB", "Pratos dB",
                            "Clique %", "Bumbo Hz", "Caixa Hz", "Drive %", "Velocity %" };

    for (size_t i = 0; i < botoes.size(); ++i)
    {
        auto& b = botoes[i];
        b.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        b.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
        b.rotulo.setText(nomes[i], juce::dontSendNotification);
        b.rotulo.setJustificationType(juce::Justification::centred);
        b.ligacao = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processador.params, ids[i], b.slider);
        addAndMakeVisible(b.slider);
        addAndMakeVisible(b.rotulo);
    }

    for (int i = 0; i < 2; ++i)
    {
        carregar[(size_t) i].onClick = [this, i] { escolherSample(i); };
        remover[(size_t) i].setButtonText("X");
        remover[(size_t) i].onClick = [this, i] { processador.removerSample(i); atualizarNomes(); };
        addAndMakeVisible(carregar[(size_t) i]);
        addAndMakeVisible(remover[(size_t) i]);
    }

    mapa.addItemList({ "Mapa: Toontrack (EZdrummer / Superior)", "Mapa: General MIDI" }, 1);
    ligacaoMapa = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processador.params, "mapa", mapa);
    addAndMakeVisible(mapa);

    atualizarNomes();
    setSize(760, 500);
    startTimerHz(30);
}

BateriaEditor::~BateriaEditor() { setLookAndFeel(nullptr); }

void BateriaEditor::atualizarNomes()
{
    const char* pecas[] = { "BUMBO", "CAIXA", "TOM AGUDO", "TOM MEDIO", "SURDO", "CHIMBAL",
                            "CHIMBAL ABERTO", "CRASH", "RIDE", "CUPULA", "CHINA" };
    for (size_t i = 0; i < pads.size(); ++i)
        pads[i].nome = pecas[i];

    carregar[0].setButtonText(processador.arquivoSample(0) == juce::File() ? "Carregar sample do bumbo"
                              : "Bumbo: " + processador.arquivoSample(0).getFileName());
    carregar[1].setButtonText(processador.arquivoSample(1) == juce::File() ? "Carregar sample da caixa"
                              : "Caixa: " + processador.arquivoSample(1).getFileName());
    repaint();
}

void BateriaEditor::escolherSample(int indice)
{
    seletor = std::make_unique<juce::FileChooser>("Escolha um sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    seletor->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, indice](const juce::FileChooser& fc)
        {
            const auto arq = fc.getResult();
            if (arq != juce::File() && processador.carregarSample(indice, arq))
                atualizarNomes();
        });
}

void BateriaEditor::filesDropped(const juce::StringArray& lista, int x, int y)
{
    for (int i = 0; i < 2; ++i)
        if (pads[(size_t) i].getBounds().contains(x, y) && ! lista.isEmpty())
            if (processador.carregarSample(i, juce::File(lista[0])))
                atualizarNomes();
}

void BateriaEditor::timerCallback()
{
    for (size_t i = 0; i < pads.size(); ++i)
    {
        const int agora = processador.batidas[i].load();
        const float antes = pads[i].brilho;
        pads[i].brilho = agora != vistas[i] ? 1.0f : antes < 0.02f ? 0.0f : antes * 0.75f;
        vistas[i] = agora;
        if (std::abs(antes - pads[i].brilho) > 0.001f)
            pads[i].repaint();
    }
}

void BateriaEditor::paint(juce::Graphics& g)
{
    g.fillAll(fundo);
    g.setColour(sangue);
    g.setFont(juce::FontOptions(30.0f, juce::Font::bold));
    g.drawText("METAL BATERIA", 16, 8, getWidth() - 32, 40, juce::Justification::centredLeft);
}

void BateriaEditor::resized()
{
    auto area = getLocalBounds().reduced(12);
    mapa.setBounds(area.removeFromTop(44).removeFromRight(300).reduced(0, 7));

    // pratos em cima, tambores embaixo
    auto linha = area.removeFromTop(90);
    const int pratos[] = { ChimbalF, ChimbalA, Crash, China, Ride, Cupula };
    const int larguraPrato = linha.getWidth() / 6;
    for (int p : pratos)
        pads[(size_t) p].setBounds(linha.removeFromLeft(larguraPrato));

    linha = area.removeFromTop(100);
    const int tambores[] = { Bumbo, Caixa, TomAgudo, TomMedio, Surdo };
    const int larguraTambor = linha.getWidth() / 5;
    for (int p : tambores)
        pads[(size_t) p].setBounds(linha.removeFromLeft(larguraTambor));

    area.removeFromTop(8);
    linha = area.removeFromTop(30);
    const int metade = linha.getWidth() / 2;
    for (size_t i = 0; i < 2; ++i)
    {
        auto parte = linha.removeFromLeft(metade).reduced(3, 0);
        remover[i].setBounds(parte.removeFromRight(32));
        carregar[i].setBounds(parte);
    }

    area.removeFromTop(8);
    const int largura = area.getWidth() / 5, altura = area.getHeight() / 2;
    for (size_t i = 0; i < botoes.size(); ++i)
    {
        juce::Rectangle<int> celula(area.getX() + (int) (i % 5) * largura,
                                    area.getY() + (int) (i / 5) * altura, largura, altura);
        botoes[i].rotulo.setBounds(celula.removeFromTop(18));
        botoes[i].slider.setBounds(celula);
    }
}
