# Narrative Controller + Narrative Code — 30 Fluxos Prontos de Desenvolvimento

Cada um dos 30 fluxos abaixo está implementado como um grafo real em `assets/samples/narrative_flows/flow_XX_*.json` e é automaticamente transpilado pelo **Narrative Code** (`apps/editor/narrative_codegen.hpp`) em código C++20 nativo (`.tool.cpp`) seguindo a **hierarquia inata de 6 fases**:

1. **Fase 1 — Declarações & Estado** (`struct NarrativeState`)
2. **Fase 2 — Criação & Inicialização** (`ToolScript_Start`)
3. **Fase 3 — Entradas & Gatilhos** (`ToolScript_Update` — topo: `input`, `onvar`, `timer`)
4. **Fase 4 — Loops & Atualização** (`ToolScript_Update` — corpo: `update`, `loop`, `delay`, `move`, `ui`, `camera`, `particle`, `material`)
5. **Fase 5 — Eventos & Callbacks** (`ToolScript_OnEvent`: `trigger`, `collision`, `damage`, `dialogue`, `quest`, `emit`, `savepoint`/`loadpoint`)
6. **Fase 6 — Limpeza & Encerramento** (`ToolScript_Cleanup`: `cleanup`, `destroy`)

---

### 01. Porta com Cartao de Acesso
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_01_porta_cartao.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/keycard_door.tool.cpp`
- **Objetos Controlados:** `Player`, `Door`, `KeycardUI`
- **Inputs:** Input tecla E + variavel hasKeycard
- **Outputs:** Abertura da porta (move), som (audio) e aviso HUD (ui)
- **Fluxo de Funcionamento:** 8 blocos / 5 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 02. Sistema de Vida, Dano e Respawn
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_02_vida_dano_respawn.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/health_respawn.tool.cpp`
- **Objetos Controlados:** `Player`, `HealthBar`, `SpawnPoint`
- **Inputs:** Evento OnDamage + variavel hp
- **Outputs:** Reducao de HP, som de dano, respawn e reset de HP
- **Fluxo de Funcionamento:** 8 blocos / 5 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 03. Coleta de Moedas e Placar HUD
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_03_coleta_moedas_hud.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/coin_hud.tool.cpp`
- **Objetos Controlados:** `Player`, `Coin`, `ScoreText`
- **Inputs:** Colisao com moeda (OnCoinPickup)
- **Outputs:** Incremento de moedas, destruicao da moeda, particula e atualizacao do HUD
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 04. Patrulha e Perseguicao de Inimigo
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_04_patrulha_inimigo.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/enemy_patrol.tool.cpp`
- **Objetos Controlados:** `Enemy`, `Player`, `AlertIcon`
- **Inputs:** Update continuo + variavel playerDist
- **Outputs:** Movimento de patrulha ou perseguicao e alerta visual
- **Fluxo de Funcionamento:** 7 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 05. Checkpoint com SavePoint e LoadPoint
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_05_checkpoint_save_load.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/checkpoint_save.tool.cpp`
- **Objetos Controlados:** `Player`, `CheckpointFlag`, `SaveBanner`
- **Inputs:** Evento OnCheckpoint / Input F9
- **Outputs:** Salva estado no slot 1, toca audio, ou carrega ultimo checkpoint
- **Fluxo de Funcionamento:** 6 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 06. Transicao de Fase de Chefe (Boss)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_06_transicao_fase_boss.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/boss_phase.tool.cpp`
- **Objetos Controlados:** `Boss`, `ArenaLight`, `BossMusic`
- **Inputs:** Variavel bossHp <= 50%
- **Outputs:** Troca material para enraivecido, ativa particulas de fogo e musica fase 2
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 07. Dialogo Ramificado com NPC
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_07_dialogo_npc_ramificado.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/npc_dialogue.tool.cpp`
- **Objetos Controlados:** `Player`, `NPC_Guide`, `DialogueBox`
- **Inputs:** Input E + variavel reputation
- **Outputs:** Exibe dialogo amigavel ou hostil e atualiza reputacao
- **Fluxo de Funcionamento:** 6 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 08. Cadeia de Missoes (Quest Chain)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_08_cadeia_missoes.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/quest_chain.tool.cpp`
- **Objetos Controlados:** `QuestManager`, `QuestHUD`, `RewardChest`
- **Inputs:** Eventos OnQuestStart e OnQuestGoal
- **Outputs:** Avanca estado da missao, atualiza HUD e libera recompensa
- **Fluxo de Funcionamento:** 6 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 09. Puzzle de Alavanca Temporizada
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_09_puzzle_alavanca_tempo.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/timed_lever.tool.cpp`
- **Objetos Controlados:** `Lever`, `Gate`, `TimerHUD`
- **Inputs:** Input E + Delay de 5 segundos
- **Outputs:** Abre portao por 5 segundos e fecha automaticamente apos o tempo
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 10. Ciclo Dia e Noite Automatico
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_10_ciclo_dia_noite.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/day_night_cycle.tool.cpp`
- **Objetos Controlados:** `GlobalLight`, `SkyController`, `ClockUI`
- **Inputs:** Timer periodico de 1 segundo
- **Outputs:** Avanca hora do dia e dispara evento OnNightfall ao anoitecer
- **Fluxo de Funcionamento:** 6 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 11. Inventario: Coletar e Usar Pocao
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_11_inventario_pocao.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/potion_inventory.tool.cpp`
- **Objetos Controlados:** `Player`, `Potion`, `InventoryUI`
- **Inputs:** Input H + variavel potions > 0
- **Outputs:** Consome 1 pocao, restaura +40 HP e toca som de cura
- **Fluxo de Funcionamento:** 7 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 12. Armadilha de Zona (Trigger Trap)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_12_armadilha_zona.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/spike_trap.tool.cpp`
- **Objetos Controlados:** `SpikeTrap`, `Player`, `TrapAudio`
- **Inputs:** Colisao OnTrapEnter
- **Outputs:** Aplica dano imediato, ativa som metalico e particula de impacto
- **Fluxo de Funcionamento:** 5 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 13. Plataforma Elevador em Loop
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_13_elevador_loop.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/elevator_loop.tool.cpp`
- **Objetos Controlados:** `ElevatorPlatform`, `CallButton`
- **Inputs:** Timer de 3 segundos
- **Outputs:** Alterna andar 0 e andar 1 e move a plataforma
- **Fluxo de Funcionamento:** 8 blocos / 5 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 14. Audio de Passos por Superficie
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_14_audio_passos_superficie.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/footstep_surface.tool.cpp`
- **Objetos Controlados:** `Player`, `FootstepAudio`
- **Inputs:** Evento OnStep + variavel surfaceType
- **Outputs:** Reproduz som de grama ou pedra conforme o terreno
- **Fluxo de Funcionamento:** 6 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 15. Controle de Municao e Recarga
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_15_arma_municao_recarga.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/weapon_ammo.tool.cpp`
- **Objetos Controlados:** `Weapon`, `AmmoHUD`, `MuzzleFlash`
- **Inputs:** Input MouseLeft (tiro) e R (recarga)
- **Outputs:** Desconta bala, ativa particula ou recarrega pente para 30
- **Fluxo de Funcionamento:** 8 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 16. Medidor de Furtividade (Stealth)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_16_medidor_furtividade.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/stealth_meter.tool.cpp`
- **Objetos Controlados:** `Player`, `Guard`, `StealthBar`
- **Inputs:** Variavel detection >= 100
- **Outputs:** Dispara alarme geral, muda cor da luz e emite OnSpotted
- **Fluxo de Funcionamento:** 5 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 17. Cutscene com Troca de Camera
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_17_cutscene_troca_camera.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/cutscene_camera.tool.cpp`
- **Objetos Controlados:** `MainCamera`, `CutsceneCamera`, `SubtitleUI`
- **Inputs:** Evento OnCutsceneStart
- **Outputs:** Alterna para CutsceneCamera, exibe legenda e retorna apos 4s
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 18. Controlador de Clima e Chuva
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_18_clima_particulas.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/weather_controller.tool.cpp`
- **Objetos Controlados:** `WeatherController`, `RainParticles`, `AmbientAudio`
- **Inputs:** Timer de 30s + variavel rainActive
- **Outputs:** Liga particulas de chuva e som ambiente
- **Fluxo de Funcionamento:** 5 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 19. Loja: Compra de Item com Ouro
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_19_loja_compra_item.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/shop_purchase.tool.cpp`
- **Objetos Controlados:** `ShopUI`, `Player`, `ItemIcon`
- **Inputs:** Evento OnBuySword + variavel gold >= 50
- **Outputs:** Debita 50 de ouro, entrega item e atualiza HUD
- **Fluxo de Funcionamento:** 8 blocos / 5 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 20. Sistema de Conquistas (Achievement)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_20_conquista_desbloqueio.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/achievement_unlock.tool.cpp`
- **Objetos Controlados:** `AchievementBanner`, `StatsTracker`
- **Inputs:** Variavel enemiesDefeated >= 10
- **Outputs:** Exibe banner de conquista e toca fanfarra
- **Fluxo de Funcionamento:** 5 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 21. Spawner de Ondas de Inimigos (Loop)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_21_horda_spawner_loop.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/wave_spawner.tool.cpp`
- **Objetos Controlados:** `WaveSpawner`, `WaveHUD`
- **Inputs:** Evento OnNextWave + Loop de 5 inimigos
- **Outputs:** Spawna 5 inimigos em sequencia e incrementa contador de onda
- **Fluxo de Funcionamento:** 5 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 22. Estamina e Trava de Corrida (Sprint)
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_22_estamina_corrida.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/stamina_sprint.tool.cpp`
- **Objetos Controlados:** `Player`, `StaminaBar`
- **Inputs:** Input LeftShift + variavel stamina > 5
- **Outputs:** Consome estamina ao correr e regenera no timer
- **Fluxo de Funcionamento:** 7 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 23. Terminal Interativo / Hack
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_23_terminal_hack.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/terminal_hack.tool.cpp`
- **Objetos Controlados:** `Terminal`, `SecurityDoor`, `HackUI`
- **Inputs:** Input E + Delay 2s
- **Outputs:** Desativa seguranca, muda material do terminal para verde e emite OnHackDone
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 24. Barril Destrutivel em Cadeia
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_24_barril_explosivo.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/explosive_barrel.tool.cpp`
- **Objetos Controlados:** `ExplosiveBarrel`, `ExplosionFX`, `ExplosionAudio`
- **Inputs:** Evento OnBarrelHit
- **Outputs:** Explosao de particulas, som, dano em area e destruicao do barril
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 25. Portal de Teleporte Instantaneo
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_25_portal_teleporte.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/portal_teleport.tool.cpp`
- **Objetos Controlados:** `Player`, `PortalA`, `PortalB`
- **Inputs:** Colisao OnPortalEnter
- **Outputs:** Move jogador para PortalB, ativa particula magica e som
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 26. Entrar e Sair de Veiculo
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_26_veiculo_entrar_sair.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/vehicle_toggle.tool.cpp`
- **Objetos Controlados:** `Player`, `Car`, `CarCamera`
- **Inputs:** Input F + variavel inVehicle
- **Outputs:** Alterna entre camera do jogador e camera do carro
- **Fluxo de Funcionamento:** 8 blocos / 5 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 27. Timer de Oxigenio Submerso
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_27_oxigenio_submerso.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/underwater_oxygen.tool.cpp`
- **Objetos Controlados:** `Player`, `OxygenBar`
- **Inputs:** Timer 1s + variavel underwater == 1
- **Outputs:** Reduz oxigenio e aplica dano se zerar
- **Fluxo de Funcionamento:** 7 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 28. Multiplicador de Combo com Reset
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_28_combo_multiplicador.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/combo_multiplier.tool.cpp`
- **Objetos Controlados:** `Player`, `ComboUI`
- **Inputs:** Evento OnHit + Delay 3s
- **Outputs:** Incrementa combo e zera automaticamente se ficar 3s sem acertar
- **Fluxo de Funcionamento:** 6 blocos / 4 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 29. Sequencia Guiada de Tutorial
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_29_sequencia_tutorial.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/tutorial_sequence.tool.cpp`
- **Objetos Controlados:** `TutorialHUD`, `Player`
- **Inputs:** Start da cena + Input W e Space
- **Outputs:** Mostra dicas progressivas na tela conforme o jogador aprende
- **Fluxo de Funcionamento:** 5 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).

### 30. Game Over, Limpeza e Restart
- **Arquivo do Grafo:** `assets/samples/narrative_flows/flow_30_gameover_restart.json`
- **Código Gerado (Narrative Code):** `Scripts/Narrative/gameover_restart.tool.cpp`
- **Objetos Controlados:** `GameOverUI`, `SceneController`, `Player`
- **Inputs:** Evento OnGameOver + Cleanup
- **Outputs:** Exibe tela de Game Over, limpa recursos temporarios e reinicia variaveis
- **Fluxo de Funcionamento:** 7 blocos / 3 conexões — compilado na ordem inata das 6 fases (`State → Start → Input/Triggers → Update/Loops → Events → Cleanup`).
