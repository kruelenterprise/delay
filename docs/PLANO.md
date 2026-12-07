# CHRONOS DELAY — plano de integração e estado

Fonte: `docs/ED_AUDIO_CHRONOS_MD.md` (v1.0). Regra do dono: nada é "pronto" sem compilar E testar; o que não foi medido é dito.

## Como os pedais entram no PEDAL BOARD
Cada pedal vive num repositório próprio, entra no `pedalboard` como submódulo (`external/<nome>`) e um adaptador `Source/Board/<Nome>Pedal.h` o liga à cadeia (`Pedal.h`: parâmetros por id, `process(l, r, n)`, bypass, blob de estado). CHRONOS segue o mesmo caminho: núcleo aqui (`Source/Chronos/`), adaptador no pedalboard (fase 2).
O gravador compartilhado PRISM/AETHER (repositório `chorus`) será reutilizado na tela MAIN (fase 2).

## Fase 1 — núcleo (ESTA ENTREGA)
Implementado e testado (`Tests/test_chronos.cpp`, 172 verificações; também limpo com AddressSanitizer + UBSan):
- `FractionalDelay`: linha circular, interpolação Lagrange cúbica, capacidade 10 s + margem de modulação, pré-alocada em `prepare`.
- `Engine` (A e B independentes) com modos **01 Classic Analog BBD, 04 Classic Tape, 09 Crystal Digital, 12 Ping-Pong** (os outros 26 do quadro da spec NÃO existem ainda; ids não suportados caem em Crystal e `unsupportedMode` sinaliza).
- `Processor`: roteamentos **Parallel, Series, Cross, Split (Linkwitz-Riley 4ª ordem)**, blend A/B, dry/wet (equal-power), trims ±24 dB, ducking, PANIC (rampa 50 ms → limpeza em etapas de 4096 amostras por bloco → só volta com `panicRelease()`).
- Matriz de feedback: soma por linha |feedback próprio| + cross recebido ≤ 0,95 (norma-∞ < 1); filtros do laço com |H| ≤ 1; saturação e limitador com inclinação ≤ 1; cross-feedback com atraso mínimo de 1 amostra.
- `TempoClock`: ms = 60000/BPM × semínimas (normal/pontuada/tercina); acima de 10 s **sinaliza** (`limited`/`timeLimited`), não trunca em silêncio. Tempo do host quando válido, manual como reserva.
- `TapBank`: até 32 taps feedforward (offset, ganho, pan, enable/mute/solo), soma normalizada.
- Parâmetros: tabela única com ids estáveis, faixas e defaults da spec §5 (`Params.h`); `Mailbox` triple-buffer sem lock entre UI e áudio.
- Medido nos testes: posição/ganho/polaridade dos ecos (44,1/48/88,2/96/192 kHz), blocos variáveis (saída idêntica bit a bit), mix 0 = entrada intacta, latência 0, Ping-Pong alternando, 4 roteamentos, recombinação do Split (±0,1 dB), compatibilidade mono, estabilidade extrema (4 modos × 4 roteamentos, feedback e cross máximos, parâmetros mudando a cada 3 blocos, 6 s), PANIC, ducking, TapBank, **zero alocações em `process()`**.

NÃO implementado / não medido na fase 1:
- Os outros 26 modos; ressonância (Q) dos filtros; estágio de válvula e oversampling; Evolution Matrix; Sequencer/Euclidean; granular/pitch/reverse/spectral/freeze; Time Morph.
- A mudança de tempo usa deslizamento (glide de pitch) em todos os modos; o crossfade entre duas cabeças de leitura (spec §6) fica para a fase 4.
- Taps ainda não têm destino por engine (A/B) nem pitch/filtros por tap.
- Todos os testes rodaram em Linux, x86-64. **Nada foi medido em Mac/Windows, em DAW real, nem CPU/memória em hardware real** (a spec manda medir só em hardware real, sem inventar números).
- Modelagem "analógica" é aproximada; nenhuma fidelidade a hardware é alegada.

## Próximas fases
2. Adaptador `ChronosPedal` no pedalboard (submódulo, parâmetros, estado, bypass com cauda), pedal 450×696 (arte já enviada), telas MAIN + ENGINES, gravador compartilhado, presets de fábrica, undo/redo e A/B.
3. TapDesigner + EvolutionMatrix + Sequencer/Euclidean + MagneticEngine e as telas TEMPORAL/SEQUENCER/MAGNETIC.
4. Spectral, pitch/granular, reverse, freeze, válvula e demais modos; latência e CPU.
5. Plugin AU/VST3/AUv3, acessibilidade, múltiplas instâncias, persistência, relatório de limitações.

## Pendências de decisão (dono)
- Disponibilidade comercial do nome "CHRONOS DELAY" não foi verificada (a spec manda não alegar). Antes de vender: busca de marca.
- A arte mostra "®" ao lado de ED AUDIO nas telas; a spec pede **sem** símbolo ® não autorizado. Só use se a marca estiver registrada.
