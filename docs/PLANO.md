# CHRONOS DELAY — plano de integração e estado

Fonte: `docs/ED_AUDIO_CHRONOS_MD.md` (v1.0). Regra do dono: nada é "pronto" sem compilar E testar; o que não foi medido é dito.

## Como os pedais entram no PEDAL BOARD
Cada pedal vive num repositório próprio, entra no `pedalboard` como submódulo (`external/<nome>`) e um adaptador `Source/Board/<Nome>Pedal.h` o liga à cadeia (`Pedal.h`: parâmetros por id, `process(l, r, n)`, bypass, blob de estado). CHRONOS segue o mesmo caminho: núcleo aqui (`Source/Chronos/`), adaptador no pedalboard (fase 2).
O gravador compartilhado PRISM/AETHER (repositório `chorus`) será reutilizado na tela MAIN (fase 2).

## Estado atual — núcleo DSP completo (fases 1 a 4 do DSP), UI/plugin ainda NÃO
Testes (Linux x86-64): `test_chronos` 173, `test_modules` 45, `test_modes` 35 verificações, 0 falhas; as três também limpas com AddressSanitizer + UBSan.

Implementado e testado:
- **30 modos** (`Engine.h`, tabela `ModeSpec`: configurações sobre módulos compartilhados, não 30 cópias). Medido: shimmer (2º eco sobe 1 oitava, 1º fica em 1 kHz), harmônico (+7 st), reverso (par de cliques invertido, espaçamento de 100 ms), freeze/infinite (energia a 12 s entre 0,3x e 2x da de 2 s), espectral (6 bandas, cada uma no seu tempo), dual (L 100 ms / R 150 ms), ratio, slapback (limitado a 200 ms e feedback ≤ 20%), vintage digital (8 bits = ~128 níveis em meia escala), difuso (pico menor, energia conservada), ducking, MultiTap (32 taps), padrão rítmico, euclidiano E(3,8), sequenciador, Time Morph A→B.
- **Processor v2**: roteamentos Parallel/Series/Cross/Split; válvula com oversampling 1/2/4/8x (só quando drive>0; latência reportada e dry/wet alinhados, medido); Time Morph (A·(B/A)^m); tempo host/manual/tap (`tapTempo`); Freeze/Infinite/Bass protect; spillover; Echo Evolution (curvas) nos taps e valor final no laço.
- **Estabilidade** (medida: 30 modos × 4 roteamentos × Q 0,707 e 12, fb 95% + cross 95% nos dois engines, ruído forte e 8 s de silêncio): saída limitada, sem NaN e cauda decrescente (Infinite excluído). A norma da matriz inclui o pico dos filtros (Q), o laço por banda e a soma dos ganhos no espectral, e a soma dos ganhos das cabeças nos modos de cabeça/tambor. Dois defeitos reais foram achados e corrigidos por esses testes (Spectral+Cross crescia; tambor de 4 cabeças oscilava).
- **TapBank v2 + Sequencer**: até 32 taps no total da instância (sinaliza `tapsCapped`), destino A/B/A+B, pool de 4 vozes de pitch por engine, filtros/saturação por tap, probabilidade por ciclo, Echo Evolution Matrix (6 curvas), swing/humanize/seed, modos de reprodução (frente/trás/ping-pong/aleatório), mudanças aplicadas na fronteira do ciclo.
- Zero alocações em `process()` nos 30 modos com taps/sequenciador/evolução/válvula ativos (contador global de `operator new`); determinismo bit a bit entre instâncias; PANIC com rampa e limpeza em etapas.

Aproximações conhecidas (ditas, não escondidas):
- Mudança de tempo desliza o pitch (sem crossfade de duas cabeças); glitch usa fade curto, não crossfade sobreposto.
- A evolução no laço do engine entra como o valor FINAL da curva; nos taps usa a curva inteira.
- Feedback de modos multi-cabeça é reduzido automaticamente para manter a soma dos ganhos estável (tambor: máximo efetivo ~47% com 4 cabeças).
- Modos 17–20 só emitem taps (sem recursão). Transient protect NÃO está implementado (não expor na UI).
- Mudança de latência da válvula (ligar/desligar drive) pode dar um clique no dry; não medido.
- Modelagem "analógica" é aproximada; nenhuma fidelidade a hardware é alegada.

AINDA NÃO FEITO:
- UI JUCE (8 telas, cabeçalho, presets, undo/redo, A/B), gravador na MAIN, 24 presets de fábrica, persistência.
- Adaptador `ChronosPedal` no pedalboard + arte 450×696.
- Alvos AU/VST3 (Mac) e AUv3/iOS.
- Nada foi medido em Mac/Windows, em DAW real, nem CPU/memória em hardware real (a spec manda medir só em hardware real, sem inventar números).

## Próximas etapas
A. UI + gravador + presets (reutilizar `PrismRecorder` do repositório `chorus`).
B. Adaptador `ChronosPedal` e submódulo no pedalboard.
C. Plugin AU/VST3/AUv3 e medição em hardware real.

## Pendências de decisão (dono)
- Disponibilidade comercial do nome "CHRONOS DELAY" não foi verificada (a spec manda não alegar). Antes de vender: busca de marca.
- A arte mostra "®" ao lado de ED AUDIO nas telas; a spec pede **sem** símbolo ® não autorizado. Só use se a marca estiver registrada.
