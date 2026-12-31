#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout criarParametros()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&l](const char* id, const char* nome, float min, float max, float padrao)
    {
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { id, 1 }, nome,
              juce::NormalisableRange<float>(min, max, 0.1f), padrao));
    };
    add("geral", "Volume geral (dB)", -24, 12, 0);
    add("bumbo", "Bumbo (dB)", -24, 12, 0);
    add("caixa", "Caixa (dB)", -24, 12, 0);
    add("tons", "Tons (dB)", -24, 12, 0);
    add("pratos", "Pratos (dB)", -24, 12, -4);
    add("clique", "Clique do bumbo (%)", 0, 100, 60);
    add("bumboHz", "Afinacao do bumbo (Hz)", 35, 80, 52);
    add("caixaHz", "Afinacao da caixa (Hz)", 150, 320, 220);
    add("drive", "Saturacao (%)", 0, 100, 25);
    add("vel", "Sensibilidade (%)", 0, 100, 30);
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "mapa", 1 }, "Mapa MIDI",
          juce::StringArray { "Toontrack (EZdrummer / Superior)", "General MIDI" }, 0));
    return l;
}
}

BateriaProcessor::BateriaProcessor()
    : AudioProcessor(BusesProperties()
          .withOutput("Master", juce::AudioChannelSet::stereo(), true)
          .withOutput("Bumbo", juce::AudioChannelSet::stereo(), false)
          .withOutput("Caixa", juce::AudioChannelSet::stereo(), false)
          .withOutput("Tons", juce::AudioChannelSet::stereo(), false)
          .withOutput("Pratos", juce::AudioChannelSet::stereo(), false)),
      params(*this, nullptr, "estado", criarParametros())
{
    formatos.registerBasicFormats();
}

void BateriaProcessor::prepareToPlay(double taxa, int) { motor.preparar(taxa); }

bool BateriaProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    if (layout.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    for (auto& bus : layout.outputBuses)
        if (! bus.isDisabled() && bus != juce::AudioChannelSet::stereo())
            return false;

    return true;
}

void BateriaProcessor::disparar(int p, float velocity, const Ajustes& a)
{
    motor.disparar(p, velocity, a, p <= Caixa ? emUso[(size_t) p] : nullptr);
    ++batidas[(size_t) p];
}

void BateriaProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals semDenormais;
    buffer.clear();

    // pega os samples novos sem bloquear o audio; a interface libera os antigos
    {
        const juce::SpinLock::ScopedTryLockType tl(trava);
        if (tl.isLocked() && emUso != samples)
        {
            motor.soltarSamples();
            emUso = samples;
        }
    }

    auto valor = [this](const char* id) { return params.getRawParameterValue(id)->load(); };
    auto ganho = [&valor](const char* id) { return juce::Decibels::decibelsToGain(valor(id)); };

    const Ajustes a { valor("clique") / 100.0f, valor("bumboHz"), valor("caixaHz"), valor("vel") / 100.0f };
    const float drive = 1.0f + valor("drive") / 100.0f * 4.0f;
    const float geral = ganho("geral");
    const float ganhos[NumGrupos] = { ganho("bumbo") * 0.7f, ganho("caixa") * 0.6f,
                                      ganho("tons") * 0.5f, ganho("pratos") * 0.45f };

    for (int p = 0; p < NumPecas; ++p)
        if (padPendente[(size_t) p].exchange(false))
            disparar(p, 1.0f, a);

    // saida de cada grupo: o bus separado, se ativo, senao o master
    float* destino[NumGrupos][2];
    for (int g = 0; g < NumGrupos; ++g)
    {
        auto* bus = getBus(false, g + 1);
        const int indice = bus != nullptr && bus->isEnabled() ? g + 1 : 0;
        auto saida = getBusBuffer(buffer, false, indice);
        destino[g][0] = saida.getWritePointer(0);
        destino[g][1] = saida.getWritePointer(1);
    }

    const bool toontrack = valor("mapa") < 0.5f;
    auto evento = midi.cbegin();

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (; evento != midi.cend() && (*evento).samplePosition <= i; ++evento)
        {
            const auto m = (*evento).getMessage();
            if (m.isNoteOn())
            {
                const int n = m.getNoteNumber();
                const int p = toontrack ? notaToontrack(n) : notaParaPeca(n);

                if (p >= 0)
                    disparar(p, m.getFloatVelocity(), a);
                else if (p <= -2)
                    motor.abafarPeca(-2 - p);
            }
        }

        float quadro[NumGrupos][2] = {};
        motor.processar(a, quadro);

        for (int g = 0; g < NumGrupos; ++g)
            for (int c = 0; c < 2; ++c)
            {
                float x = quadro[g][c];
                if (g == GBumbo || g == GCaixa)
                    x = x * drive / (1.0f + std::abs(x * drive) * 0.6f);
                destino[g][c][i] += x * ganhos[g] * geral;
            }
    }
}

void BateriaProcessor::trocarSample(int indice, std::shared_ptr<const Sample> novo, const juce::File& arquivo)
{
    // guarda o antigo para que ele nunca seja destruido na thread de audio
    static constexpr size_t maxGuardados = 8;
    static std::vector<std::shared_ptr<const Sample>> aposentados;
    static juce::CriticalSection protecao;

    std::shared_ptr<const Sample> antigo;
    {
        const juce::SpinLock::ScopedLockType l(trava);
        antigo = samples[(size_t) indice];
        samples[(size_t) indice] = std::move(novo);
        arquivos[(size_t) indice] = arquivo;
    }

    if (antigo != nullptr)
    {
        const juce::ScopedLock l(protecao);
        aposentados.push_back(std::move(antigo));
        if (aposentados.size() > maxGuardados)
            aposentados.erase(aposentados.begin());
    }
}

bool BateriaProcessor::carregarSample(int indice, const juce::File& arquivo)
{
    std::unique_ptr<juce::AudioFormatReader> leitor(formatos.createReaderFor(arquivo));
    if (leitor == nullptr || leitor->lengthInSamples < 2)
        return false;

    // no maximo 10 segundos
    const int tamanho = (int) juce::jmin(leitor->lengthInSamples, (juce::int64) (leitor->sampleRate * 10));
    auto novo = std::make_shared<Sample>();
    novo->taxa = leitor->sampleRate;
    novo->audio.setSize((int) juce::jmin(2u, leitor->numChannels), tamanho);
    leitor->read(&novo->audio, 0, tamanho, 0, true, true);

    trocarSample(indice, std::move(novo), arquivo);
    return true;
}

void BateriaProcessor::removerSample(int indice) { trocarSample(indice, nullptr, {}); }

juce::File BateriaProcessor::arquivoSample(int indice) const
{
    const juce::SpinLock::ScopedLockType l(trava);
    return arquivos[(size_t) indice];
}

void BateriaProcessor::getStateInformation(juce::MemoryBlock& destino)
{
    auto estado = params.copyState();
    estado.setProperty("sampleBumbo", arquivoSample(0).getFullPathName(), nullptr);
    estado.setProperty("sampleCaixa", arquivoSample(1).getFullPathName(), nullptr);

    if (auto xml = estado.createXml())
        copyXmlToBinary(*xml, destino);
}

void BateriaProcessor::setStateInformation(const void* dados, int tamanho)
{
    auto xml = getXmlFromBinary(dados, tamanho);
    if (xml == nullptr)
        return;

    auto estado = juce::ValueTree::fromXml(*xml);
    params.replaceState(estado);

    int indice = 0;
    for (auto* chave : { "sampleBumbo", "sampleCaixa" })
    {
        const juce::String caminho = estado.getProperty(chave).toString();
        if (caminho.isEmpty() || ! carregarSample(indice, juce::File(caminho)))
            removerSample(indice);
        ++indice;
    }
}

juce::AudioProcessorEditor* BateriaProcessor::createEditor() { return new BateriaEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BateriaProcessor(); }
