# ED AUDIO — CHRONOS DELAY
## Temporal Multidimensional Valve Engine | v1.0
### Especificação executável para Claude Code

## 1. Objetivo e integração
Implementar um delay virtual modular profissional para guitarra, baixo, voz e sintetizadores na ED AUDIO Pedal Board. Inspecionar o repositório primeiro; reutilizar DSP, recorder, preset manager, componentes UI e roteamento existentes. Não substituir arquitetura funcional. Na ausência de infraestrutura nativa, considerar C++17/JUCE/CMake e verificar licença. Alvos: macOS standalone, AU e VST3; iOS standalone e AUv3. VST3 não é alvo iOS. Interface em inglês, desktop 1672 × 941 como referência e layout responsivo mobile. Usar a logo original ED AUDIO: o próprio E branco e D laranja formam o escudo, sem palheta adicional ou símbolo ® não autorizado. Válvula sem inscrições. Nome oficial proposto: CHRONOS DELAY.

## 2. Arquitetura DSP
Input trim → DRY recorder tap → envelope/tempo analysis (ramo de análise) → roteamento/crossover → engines A/B → wet mixer → evolution/spatial processing → valve/ducking → dry/wet mix → output trim → WET recorder tap. O dry não passa pelo feedback. Processamento float32, 44.1/48/88.2/96/192 kHz, blocos variáveis, mono/mono, mono/stereo e stereo/stereo conforme host. Nenhuma alocação, lock, logging, acesso a disco ou operação de UI no callback. Pré-alocar buffers e pools em prepare. Usar snapshots atômicos e filas SPSC para comunicação. Não reiniciar áudio ao trocar abas ou abrir editor.

## 3. Os 30 modos
Implementar como configurações e módulos DSP compartilhados, não 30 cópias do motor. Cada modo deve ter comportamento verificável e parâmetros pertinentes.

| ID | Mode | Implementação |
|---|---|---|
| 01 | Classic Analog BBD | Delay fracionário, filtragem de banda, saturação e modulação discreta |
| 02 | Vintage Analog | BBD aproximado com degradação e damping mais pronunciados |
| 03 | Tube Analog | Delay analógico aproximado com saturação assimétrica no loop |
| 04 | Classic Tape | Delay magnético aproximado, wow/flutter, filtros e saturação |
| 05 | Multi-Head Tape | Até quatro cabeçotes configuráveis com offsets e ganhos |
| 06 | Magnetic Drum | Cabeçotes espaçados, resposta e modulação periódica |
| 07 | Oil Can | Modulação irregular suavizada, filtragem escura e feedback |
| 08 | Vintage Digital | Quantização e redução de sample rate com antialias quando aplicável |
| 09 | Crystal Digital | Delay transparente de alta precisão |
| 10 | Studio Digital | Delay limpo, filtros e dinâmica |
| 11 | Dual Delay | Duas linhas independentes com tempos distintos |
| 12 | Ping-Pong | Feedback alternado L/R |
| 13 | Slapback | Eco curto, feedback baixo |
| 14 | Ratio Delay | Tempos derivados de proporções musicais |
| 15 | Stereo Cross Delay | Matriz de feedback estéreo cruzado |
| 16 | Dynamic Ducking | Atenuação wet dependente de envelope |
| 17 | MultiTap 32 | Até 32 taps programados no total da instância |
| 18 | Rhythmic Pattern | Padrões de taps sincronizados |
| 19 | Euclidean Delay | Distribuição de pulsos por algoritmo euclidiano |
| 20 | Sequence Delay | Sequenciador de até 64 passos |
| 21 | Reverse Delay | Segmentos reversos com buffers alternados e crossfade |
| 22 | Swelling Delay | Envelope de crescimento das repetições |
| 23 | Shimmer Delay | Pitch shift, normalmente +12 semitons, mix independente |
| 24 | Harmonic Delay | Intervalos de pitch configuráveis |
| 25 | Granular Delay | Grãos com janela, jitter, densidade e posição |
| 26 | Spectral Delay | Banco de seis bandas ou STFT com delay por banda |
| 27 | Diffuse Delay | Rede all-pass para difusão das repetições |
| 28 | Glitch Delay | Retrigger, stutter e manipulação de buffer com crossfade |
| 29 | Infinite Freeze | Retenção de buffer com controle de energia |
| 30 | CHRONOS Hybrid | Combinação modular de recursos compatíveis |

Não alegar reprodução fiel de hardware sem validação. Dual Delay não deve criar engines globais adicionais; utilizar linhas internas dentro do orçamento DSP.

## 4. Dual Temporal Engine e roteamento
A e B têm modo, enable, time, feedback, mix interno, filtros, modulação e pan independentes. Parallel: ambos recebem input e somam wet normalizado. Series: A wet alimenta B; blend permite ouvir A e B sem duplicar dry global. Cross: realimentação cruzada causal entre A/B, com atraso mínimo de uma amostra. Split: crossover complementar LR4, A recebe low/mid e B recebe high; tratar fase e recombinação. Blend 0–100%, crossfade suave. Não permitir ciclos de grafo de latência zero. Limitar matriz de feedback por norma induzida conservadora, incluindo ganhos máximos de filtros e estágios não lineares, com margem de estabilidade. Panic: ramp down feedback e wet, limpar buffers em etapas seguras, restaurar somente por ação explícita. Freeze e Infinite são estados específicos, não simplesmente feedback acima de 100%.

## 5. Parâmetros
IDs estáveis, valores automatizáveis quando pertinente, unidades e defaults explícitos. Por engine: time 1–10000 ms (A 375/B 500); feedback -95–95% (35); cross feedback 0–95% (0, limitado pela segurança global); sync off/on; subdivision 1/64–4 bars, dotted/triplet (quarter); tempo 30–300 BPM (120), host/manual/tap; ratio configurável; taps 1–32 total; stereo width 0–200% (100); swing 0–100% (0); humanize 0–100% (0); modulation rate 0.01–20 Hz (0.3); depth 0–100% (0); wow/flutter 0–100% (0); tape age 0–100% (0); tape speed 0.25–4x (1); pitch ±24 semitons (0); detune ±50 cents (0); diffusion 0–100% (0); bit depth 4–24 (24); low cut 20–2000 Hz (20); high cut 1–20 kHz (18000, limitado a Nyquist); resonance 0.1–12 Q (0.707). Global: ducking 0–100% (0), attack 0.1–500 ms (10), release 10–5000 ms (250), tube drive/warmth 0–100% (0/50), A/B blend 0–100% (50), mix 0–100% (35), input/output ±24 dB (0), oversampling 1/2/4/8x (2x), bass/transient protect off, spillover on. Time em ms = 60000/BPM × duração em semínimas; dotted eighth = 0.75, eighth triplet = 1/3. Tempos acima de 10 s devem ser sinalizados e limitados, sem truncamento silencioso; quatro compassos podem exceder a capacidade. Usar tempo/compasso do host quando disponível; manual fallback. Suavizar ganhos e filtros, evitar zipper noise.

## 6. Algoritmos e estabilidade
Delay circular fracionário com interpolação cúbica/Lagrange, capacidade para 10 s por linha mais margem de modulação. Delay variável: Tape Pitch com slew limitado ou crossfade entre dois read heads para mudanças sem pitch intencional. Modulação seno, triângulo, random smooth, sample-and-hold suavizado; seed independente por instância. Filtros biquad/TPT, DC blocker e limitador suave no feedback. Não confiar apenas em clipping para estabilidade. Tape: wow lento/flutter rápido, perdas de alta frequência, waveshaping e noise opcional default off; speed e head spacing determinam delay efetivo, respeitando buffer. Pitch/granular: janelas sobrepostas, normalização, compensação de latência quando necessária. Reverse causal por segmentos; comunicar latência. Spectral: crossover de seis bandas ou STFT overlap-add; filtros, tempo e feedback próprios, reconstrução testada. Valve: waveshaping assimétrico, DC blocker, warmth filter e oversampling somente no estágio não linear, ganho compensado. Ducking com envelope attack/release, wet atenuado enquanto sinal dry ativo. Width via mid/side; pan equal-power. Freeze bloqueia nova injeção e conserva energia com proteção; Infinite permite sustentação controlada, com limite e Panic. Reportar latência real ao host, alinhar dry/wet para latência computacional (não compensar o atraso musical desejado). Manter caudas com spillover e crossfade entre engines pré-alocados; limitar número de caudas simultâneas.

## 7. Temporal Echo Designer
Até 32 taps ativos no total por instância, cada um com ID, engine A/B, enable, solo/mute, offset em ms ou posição musical, gain -60–+6 dB, pan ±100%, pitch ±24 st, detune ±50 cents, HPF/LPF, diffusion e saturation 0–100%. Timeline com drag/drop, snap, zoom, seleção múltipla, duplicate/delete, reset e edição numérica. Normalizar soma com headroom. Distinguir taps feedforward programados de ecos recursivos. Echo Evolution Matrix: até 32 posições com curvas de volume, brightness, saturation, diffusion, pitch e stereo spread; interpolar pontos e aplicar a taps individuais. Evolução recursiva cumulativa via filtros/saturação no loop; não prometer controle exato de geração em feedback sobreposto. Caso seja necessário controle exato por geração, implementar cadeia finita de estágios dedicada com orçamento de CPU e memória. Exibir somente medições reais ou indicar claramente previsão/modelo.

## 8. Sequencer
64 passos máximo, cada passo com on/off, gain, pan, pitch, probability, subdivision e engine destination. Comprimento configurável, swing, humanize com limites que preservam ordem, reset/retrigger, tempo sync e edição de padrões. Euclidean generator: pulsos <= steps, rotation, accent, gerar distribuição Bjorklund ou equivalente. Eventos sample-accurate via PPQ/tempo host; clock manual quando standalone. Não alocar no áudio. Determinismo por seed salvo no preset. Alterações durante execução aplicadas em fronteira definida (passo ou ciclo), sem duplicar eventos.

## 9. Oito telas independentes
Header comum: logo oficial, CHRONOS DELAY, preset browser, save, undo/redo, A/B comparison (distinto de engine A/B), bypass, settings. Tabs MAIN, ENGINES, TEMPORAL, SEQUENCER, MAGNETIC, SPECTRAL, MODULATION, VALVE. Metal grafite escovado, cobre envelhecido, laranja assinatura #E87827, relógio/ampulheta como identidade, sem comprometer legibilidade.
- MAIN: engine A/B, mode selectors, time, feedback, mix, routing, blend, BPM/tap/sync/subdivision, timeline de ecos, stereo width, ducking, tube drive/warmth, input/output meters, Freeze, Panic, recorder completo na faixa inferior.
- ENGINES: controles independentes de A/B, routing diagram real, cross feedback, crossover, filtro, mix por engine e global blend, spillover.
- TEMPORAL: timeline dos 32 taps, tabela por tap, Evolution Matrix com seis curvas, zoom/snap/solo/mute.
- SEQUENCER: grid 64 passos paginado, lanes de gain/pan/pitch/probability, Euclidean pulses/steps/rotation, swing/humanize, sync e transporte.
- MAGNETIC: carretéis e cabeçotes vinculados ao DSP, head enable/offset/gain, tape speed/age, wow/flutter, saturation, tone, noise.
- SPECTRAL: FFT real, seis bandas configuráveis de delay/feedback/gain, crossovers, filter response, band solo/mute, bass protect.
- MODULATION: LFOs, waveform/rate/depth/phase, pitch, granular size/density/jitter/spread, diffusion, reverse, freeze e Time Morph A/B.
- VALVE: drive, warmth, saturation, bias, output compensation, oversampling, curva de transferência e análise harmônica em sinal de teste identificado. Não colocar marca na válvula.
Todos os controles conectados ao estado real, automação, tooltips, edição numérica, teclado e touch. UI a 30–60 fps com snapshots; não fabricar meters. Em mobile, recorder permanece na MAIN com layout adaptável.

## 10. Recorder obrigatório na MAIN
Reutilizar o componente compartilhado PRISM/AETHER. REC, PLAY, PAUSE, STOP, REW, FF, LOOP, waveform, timecode, duração, zoom, seek, marcadores A/B, source DRY/WET/BOTH, import/export WAV, seleção de take, clear com confirmação, monitor/gain e meters. Loop [A,B) sample-accurate, crossfade opcional 5 ms. REW/FF ±5 s com clamp. Pause preserva cursor, Stop retorna a A se loop ativo ou início. REC cria take sem sobrescrever. DRY captura live input pré-DSP; WET captura saída processada; BOTH cria dois arquivos alinhados. Playback DRY reinjeta sinal antes dos engines para experimentar parâmetros sem tocar novamente; WET reproduz pós-DSP sem reprocessar por padrão. Live input desligado durante playback por padrão; monitor explícito. Não capturar playback recursivamente salvo render solicitado. Estados Idle/Recording/Playing/Paused, flag loop independente; finalizar gravação antes de reproduzir. WAV PCM24 ou float32, taxa nativa; import resample em worker. Ring buffers SPSC pré-alocados, escrita/leitura/prefetch e waveform min/max fora da thread de áudio. Limite inicial 10 min/take configurável, checar espaço e reportar overrun. Record Tail: após parar captura dry, continuar wet até nível RMS abaixo de -80 dBFS por 500 ms ou limite configurável (default 30 s, máximo 120 s); Freeze/Infinite exigem limite explícito. Preservar alinhamento BOTH com metadados e padding opcional. Loop Sync: snap de marcadores a grid BPM/compasso selecionado, desabilitado por padrão; não time-stretch automaticamente. Export dry original ou render wet com parâmetros atuais e tail; worker/offline separado. Persistir referências de takes e permissões sandbox, tratar arquivo ausente. Recorder continua ao fechar editor/bypass; remover instância finaliza worker de forma segura. Host stop não controla transport local por padrão. Em plugin, usar áudio recebido do host, sem microfone independente.

## 11. Pedal e identidade visual
PNG RGBA 450 × 696 px (3x do slot 150 × 232), cantos raio 42 px. Footswitch centro (225,612), diâmetro 100 px; apenas essa área alterna bypass. LED overlay vermelho desenhado pelo app, centro (225,537), asset com soquete escuro sem iluminação. Área x336–408/y15–87 livre para botão X. Textos a pelo menos 24 px das bordas. Logo original ED AUDIO (monograma em escudo E branco/D laranja). CHRONOS e DELAY em duas linhas grandes, legíveis no slot de 150 px de largura, com contraste alto e destaque comparável; subtítulo menor: Temporal Multidimensional Valve Engine. Arte central de relógio medieval/ampulheta e engrenagens, metal grafite e cobre. Nenhum knob, parâmetro ou switch adicional. Clique no corpo abre editor sem reiniciar processamento. Estado por UUID, duplicatas independentes e reorder preservando estado DSP. Mockups são referências; dimensões e hitboxes desta especificação prevalecem.

## 12. Presets de fábrica
Guitar: Vintage Tape, Classic BBD, Lead Echo, Stereo Rock. Blues: Tube Slapback, Warm Analog, Magnetic Blues. Worship: Dotted Eighth, Heavenly Echo, Eternal Shimmer. Bass: Tight Analog, Bass Slap, Deep Dub. Vocal: Studio Slap, Vocal Ducking, Crystal Echo. Cinematic: Time Portal, Infinite Space, Temporal Atmosphere. Experimental: Reverse Time, Granular Clock, Spectral Ghost. Rhythmic: Euclidean Orbit, PolyRhythm, Sequential Echo. Presets devem conter parâmetros válidos e ser auditados; não incluir gravações. Persistência versionada, A/B comparison, migration e defaults seguros.

## 13. Implementação incremental
1. Inspecionar repo, criar plano de integração e testes. Core: ChronosProcessor, DelayEngine, FractionalDelay, FeedbackMatrix, TempoClock, TapBank. Implementar Crystal, BBD aproximado, Tape, Ping-Pong e quatro roteamentos.
2. Integrar recorder compartilhado, MAIN, presets, pedal e automação. Validar dry playback, loop, export e tail.
3. Implementar TapDesigner, EvolutionMatrix, RhythmSequencer, MagneticEngine e telas correspondentes.
4. Implementar SpectralEngine, Pitch/Granular, Reverse, Freeze, ValveStage e demais modos; validar latência e CPU.
5. Testar integração macOS/iOS, AU/AUv3/VST3 conforme plataforma, acessibilidade, multi-instance e persistência. Entregar código compilável, instruções build e relatório de limitações. Não simular funcionalidades com UI sem DSP.

## 14. Testes e critérios de aceitação
Impulse: taps em posições esperadas, polaridade e ganho de feedback corretos, roteamentos e sincronização musical. Seno/noise/silêncio: ausência de NaN/Inf, aliasing medido, estabilidade extrema inclusive cross feedback, panic, freeze e mudanças rápidas. Validar alinhamento dry/wet, latência reportada, mono compatibility, crossover reconstruction, spillover e preset transitions. Testar sample rates, blocos variáveis, host tempo/compasso/seek, 32 taps, 64 passos, múltiplas instâncias e recorder 10 min, disk full, loop sample accurate, pause, seek, tail, import/export e fechamento de editor. Medir CPU/memória em hardware real a 48 kHz/64 e 128 samples; definir orçamento após baseline, sem inventar benchmarks. MAIN obrigatoriamente com recorder e LOOP; DELAY e CHRONOS legíveis no pedal reduzido; logo original; somente footswitch e LED; oito telas conectadas ao estado. Não alegar superioridade sonora, disponibilidade comercial do nome ou fidelidade analógica sem verificação.
