#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <memory>

enum Peca { Bumbo, Caixa, TomAgudo, TomMedio, Surdo, ChimbalF, ChimbalA, Crash, Ride, Cupula, China, NumPecas };
enum Grupo { GBumbo, GCaixa, GTons, GPratos, NumGrupos };

// Mapa Toontrack (Superior Drummer 3). >= 0: peca; -1: sem som;
// <= -2: abafa a peca (-2 - valor)
inline int notaToontrack(int n)
{
    static constexpr int tabela[128] = {
         -1,  -1,  -1,  -1,  -1,  -1,   1,   5,   5,   5,   5,   5,   5,   6,   6,   6,
          6,   6,   5,   5,   5,   5,   5,   6,   6,   6,   6,   7,   7,   7,   8,   7,
         10,   1,   0,   0,   0,   1,   1,   1,   1,   4,   5,   4,   5,   3,   6,   2,
          2,   7,  -9,   8,  10,   9, -12,   7,  -9,   7,  -9,   8,   6,   5,   5,   5,
          5,  -1,   1,   1,   1,   1,   1,   1,   4,   4,   4,   4,   1,   3,   3,   2,
          2,   2,   2,  -9,   7,   7,   7,   7,   7,   7,   7,   7,   7,   7,  -9,  -9,
          7,   7,   7,   7,   7,   7,   7,   7,   7,   7,  -9, -12,  10,  10,  10,  10,
         10,   8,   9,   8,   8,   9, -10,   5,   5,   6,   6,   6,   6,   1,   1,   1 };
    return n >= 0 && n < 128 ? tabela[n] : -1;
}

inline int notaParaPeca(int n)
{
    switch (n)
    {
        case 35: case 36:          return Bumbo;
        case 37: case 38: case 40: return Caixa;
        case 48: case 50:          return TomAgudo;
        case 45: case 47:          return TomMedio;
        case 41: case 43:          return Surdo;
        case 42: case 44:          return ChimbalF;
        case 46:                   return ChimbalA;
        case 49: case 55: case 57: return Crash;
        case 51: case 59:          return Ride;
        case 53:                   return Cupula;
        case 52:                   return China;
        default:                   return -1;
    }
}

inline Grupo grupoDe(int p)
{
    return p == Bumbo ? GBumbo : p == Caixa ? GCaixa : p <= Surdo ? GTons : GPratos;
}

struct Sample
{
    juce::AudioBuffer<float> audio;
    double taxa = 44100.0;
};

struct Ajustes
{
    float clique = 0.6f, afinacaoBumbo = 52.0f, afinacaoCaixa = 220.0f, sensibilidade = 0.3f;
};

class Motor
{
public:
    void preparar(double novaTaxa) { sr = novaTaxa; limpar(); }
    void limpar() { for (auto& par : vozes) for (auto& v : par) v = {}; }

    void disparar(int p, float velocity, const Ajustes& a, std::shared_ptr<const Sample> sample)
    {
        // apaga suavemente a voz anterior (evita estalos em blast beats)
        abafar(vozes[p][prox[p]], 0.004);
        prox[p] = 1 - prox[p];

        if (p == ChimbalF)
            for (auto& v : vozes[ChimbalA])
                abafar(v, 0.008);

        auto& v = vozes[p][prox[p]];
        v = {};
        v.ativa = true;
        v.amp = (1.0f - a.sensibilidade) + a.sensibilidade * velocity;
        v.sample = sample.get();
    }

    void abafarPeca(int p) { for (auto& v : vozes[p]) abafar(v, 0.012); }

    // um sample precisa continuar vivo enquanto houver voz tocando
    void soltarSamples() { for (auto& par : vozes) for (auto& v : par) if (v.sample != nullptr) v = {}; }

    // soma um quadro estereo de cada grupo em saida[grupo][canal]
    void processar(const Ajustes& a, float (&saida)[NumGrupos][2])
    {
        static constexpr float pan[NumPecas] = { 0, 0, -0.35f, 0.05f, 0.45f, -0.4f, -0.4f, -0.5f, 0.4f, 0.4f, 0.55f };

        for (int p = 0; p < NumPecas; ++p)
            for (auto& v : vozes[p])
            {
                if (! v.ativa)
                    continue;

                float e = 0.0f, d = 0.0f;

                if (v.sample != nullptr)
                    lerSample(v, e, d);
                else
                    e = d = (float) sintetizar(p, v, a);

                const float g = v.amp * (float) v.ganho;
                v.ganho *= v.abafamento;
                v.t += 1.0 / sr;

                if (v.ganho < 0.001)
                    v.ativa = false;

                const int grupo = grupoDe(p);
                saida[grupo][0] += e * g * (1.0f - pan[p]);
                saida[grupo][1] += d * g * (1.0f + pan[p]);
            }
    }

private:
    struct Voz
    {
        bool ativa = false;
        float amp = 0;
        double t = 0, fase1 = 0, fase2 = 0, pos = 0;
        double ganho = 1, abafamento = 1, pb = 0, pa = 0;
        const Sample* sample = nullptr;
    };

    std::array<std::array<Voz, 2>, NumPecas> vozes {};
    std::array<int, NumPecas> prox {};
    juce::Random rng;
    double sr = 44100.0;

    static constexpr double doisPi = juce::MathConstants<double>::twoPi;

    void abafar(Voz& v, double tempo) { v.abafamento = std::exp(-1.0 / (tempo * sr)); }
    double ruido() { return rng.nextDouble() * 2.0 - 1.0; }
    double coefFiltro(double fc) const { return 1.0 - std::exp(-doisPi * juce::jmin(fc, sr * 0.45) / sr); }
    double passaAlta(Voz& v, double x, double fc) { v.pa += coefFiltro(fc) * (x - v.pa); return x - v.pa; }
    double passaBaixa(Voz& v, double x, double fc) { v.pb += coefFiltro(fc) * (x - v.pb); return v.pb; }
    static double env(double t, double tempo) { return std::exp(-t / tempo); }
    static double quad(double x) { return x - std::floor(x) < 0.5 ? 1.0 : -1.0; }

    // seis ondas quadradas inarmonicas
    static double metal(double t, double base)
    {
        double s = 0;
        for (double r : { 1.0, 1.483, 1.801, 2.546, 2.634, 3.903 })
            s += quad(t * base * r);
        return s / 6.0;
    }

    void lerSample(Voz& v, float& e, float& d)
    {
        const auto& b = v.sample->audio;
        const int i = (int) v.pos;

        if (i >= b.getNumSamples() - 1) { v.ativa = false; return; }

        const float fr = (float) (v.pos - i);
        const float* l = b.getReadPointer(0);
        const float* r = b.getReadPointer(juce::jmin(1, b.getNumChannels() - 1));
        e = l[i] + (l[i + 1] - l[i]) * fr;
        d = r[i] + (r[i + 1] - r[i]) * fr;
        v.pos += v.sample->taxa / sr;
    }

    double sintetizar(int p, Voz& v, const Ajustes& a)
    {
        const double t = v.t;
        double y = 0, vida = 1;

        if (p == Bumbo)
        {
            v.fase1 += (a.afinacaoBumbo + 160.0 * env(t, 0.014)) / sr;
            vida = env(t, 0.11);
            y = std::sin(doisPi * v.fase1) * vida * juce::jmin(t / 0.0008, 1.0);
            y += (passaAlta(v, ruido(), 2500) * 0.9 + std::sin(doisPi * 3800 * t) * 0.5) * env(t, 0.004) * a.clique;
        }
        else if (p == Caixa)
        {
            v.fase1 += a.afinacaoCaixa * (1.0 + 0.25 * env(t, 0.025)) / sr;
            v.fase2 += a.afinacaoCaixa * 1.62 / sr;
            const double corpo = env(t, 0.09), esteira = env(t, 0.07);
            y = (std::sin(doisPi * v.fase1) * 0.7 + std::sin(doisPi * v.fase2) * 0.35) * corpo;
            y += passaBaixa(v, passaAlta(v, ruido(), 1400), 9000) * (esteira * 0.9 + corpo * 0.3);
            vida = juce::jmax(corpo, esteira);
        }
        else if (p <= Surdo)
        {
            const double f = p == TomAgudo ? 180.0 : p == TomMedio ? 130.0 : 85.0;
            v.fase1 += f * (1.0 + 0.6 * env(t, 0.025)) / sr;
            v.fase2 += f * 1.5 / sr;
            vida = env(t, 0.16);
            y = (std::sin(doisPi * v.fase1) + std::sin(doisPi * v.fase2) * 0.25) * vida;
            y += passaAlta(v, ruido(), 3000) * env(t, 0.004) * 0.5;
        }
        else if (p == ChimbalF || p == ChimbalA)
        {
            vida = env(t, p == ChimbalF ? 0.025 : 0.22);
            y = passaAlta(v, metal(t, 540) * 0.6 + ruido() * 0.7, 7000) * vida;
        }
        else if (p == Crash)
        {
            vida = env(t, 0.7);
            y = passaAlta(v, ruido() * 0.8 + metal(t, 390) * 0.6, 3500) * (vida * 0.75 + env(t, 0.07) * 0.5);
        }
        else if (p == Ride)
        {
            vida = env(t, 0.55);
            y = passaAlta(v, metal(t, 610) + ruido() * 0.25, 4500) * vida * 0.6
              + std::sin(doisPi * 3150 * t) * env(t, 0.07) * 0.25;
        }
        else if (p == Cupula)
        {
            vida = env(t, 0.5);
            y = (std::sin(doisPi * 880 * t) * 0.4 + std::sin(doisPi * 2217 * t) * 0.3
                 + std::sin(doisPi * 3480 * t) * 0.2) * vida
              + passaAlta(v, metal(t, 610), 6000) * env(t, 0.07) * 0.3;
        }
        else
        {
            vida = env(t, 0.32);
            y = juce::jlimit(-1.0, 1.0, passaAlta(v, metal(t, 260) * 1.2 + ruido() * 0.6, 1800) * 1.8) * vida * 0.7;
        }

        if (vida < 0.0005)
            v.ativa = false;

        return y;
    }
};
