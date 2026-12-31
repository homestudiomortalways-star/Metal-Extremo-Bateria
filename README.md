# Metal Bateria

Plugin de bateria (VST3 e Standalone) para metal extremo, feito com JUCE.

## Compilar no GitHub
1. Crie um repositorio e envie todos estes arquivos, inclusive a pasta `.github`.
2. Abra a aba **Actions** e espere o fluxo "Compilar plugin".
3. Baixe o artefato do seu sistema no fim da pagina da execucao.

## Instalar
Extraia o zip interno e copie `Metal Bateria.vst3` para:
- Windows: `C:\Program Files\Common Files\VST3`
- macOS: `~/Library/Audio/Plug-Ins/VST3` (sem assinatura: `xattr -cr "Metal Bateria.vst3"`)
- Linux: `~/.vst3`

No Reaper: Preferences > Plug-ins > VST > Re-scan.

## Uso
- Mapa MIDI (seletor no topo): Toontrack (EZdrummer / Superior, padrao) ou General MIDI.
- Clique nos pads para ouvir. Arraste um WAV sobre o pad de bumbo ou caixa.
- Saidas separadas: ative os canais extras da faixa.

## Licenca
O JUCE e licenciado sob AGPLv3 ou licenca comercial (juce.com).
