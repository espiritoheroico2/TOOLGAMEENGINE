# Processo 083 — `Entity Manager` + Perfis Separados (`PN-15`) e Componente `Projectile` (`PN-18`)

> **Data:** 28/12/2026 · **Autor:** Seeker-2 · **Status:** **EXECUTADO E ENTREGUE (Juiz)** — aguarda build/ctest (`7/7` verificadores estáticos verdes).
> **Base real reaproveitada:** `isEntityManager()` (`editor_state.hpp:895`), `ensureEntityManager()` (`editor_api_init.cpp:295`), `console_scene_cmds.cpp:340,348,400` e `editor::config_preset` (`editor_scene_file.cpp:40-44`, `scenes_spriteui.hpp:407`).

---

## 1. `PN-15` — `Entity Manager` Obrigatório + Separação de Settings em 2 Arquivos

### 1.1 `Entity Manager` obrigatório e não-excluível
- **Estado atual:** `console_scene_cmds.cpp:340,348,400` e `editor_state.hpp:910` (`duplicate`) já protegem o `Entity Manager`, e `openScene()` (`editor_scene_file.cpp:50`) já chama `ensureEntityManager()`.
- **Furos a fechar:**
  1. Em `Editor::destroy(tool::Entity e)` (centralizando proteção para Hierarchy, atalho `Delete`, console e scripts): se `isEntityManager(e)`, **recusar com aviso claro** (`"The Entity Manager is required in every scene and cannot be deleted."`, traduzido em `en`/`pt-BR`/`es`) e manter o objeto intacto.
  2. Em `editor_workspace_hierarchy.cpp` (menu de contexto da Hierarchy): desabilitar visualmente a opção `Delete` / `Duplicate` quando `isEntityManager(e)`.
  3. No **Inspector** do `Entity Manager`: adicionar seletor de arquivo de perfil gráfico/sonoro (`sceneInfo.presetPath`), reutilizando `editor::config_preset::list(project.root.string())` (já usado em `scenes_spriteui.hpp:407`). Campo vazio = fallback automático para o perfil padrão em Settings.

### 1.2 Separação de `Settings` em 2 arquivos (com migração Lei 17)
- **Arquivo 1 — Projeto (`project.json`):** nome, versão, janela/formato de tela, plataforma de exportação, metadados, cena inicial.
- **Arquivo 2 — Perfis (`Configs/default.json` e `Configs/<nome>.json`):** gráficos, sombras, RT/GI, áudio (`maxVoices`, HRTF, Doppler, Reverb, Limiter), física default.
- **Migração automática (Lei 17):**
  - Ao abrir um projeto legado onde `project.json` ainda contém os blocos `"render"`/`"audio"` e `Configs/default.json` não existe:
    1. Extrair esses blocos automaticamente para `Configs/default.json` (escrita atômica `.tmp + rename`).
    2. Manter compatibilidade de leitura em `project.json` antigo por pelo menos 1 versão sem perda silenciosa de dados.
- **Teste unitário CPU-only (`apps/editor/tests/test_config_split.cpp`):**
  - Round-trip dos 2 arquivos separados.
  - Migração de `project.json` legado sem `Configs/default.json` preservando 100% dos valores.
  - `destroy(entityManager)` recusado com cena intacta.

---

## 2. `PN-18` — Componente `Projectile` com Pool/Cache Compartilhado (+ Fallback CPU)

### 2.1 Desenho mínimo e determinístico
- **Novo header puro (sem UI/SDL):** `engine/scene/include/tool/scene/projectile_pool.hpp` (`<= 120L`, todas as funções `<= 45L` ≤ 80L).
- **Componente `ProjectileComp` (trivially copyable, alinhado ao ECS):**
  - `float velocity[3]`, `float life`, `float maxLife`, `float radius`, `u32 poolId`, `u32 active`.
- **Classe `ProjectilePool`:**
  - `u32 maxCapacity = 256;` (limite configurável por emissor/cena — nunca cresce ilimitado).
  - `spawn(origin, direction, speed, maxLife)`: reutiliza o primeiro slot inativo em **O(1)** (`freeList_`); se o pool estiver cheio, retorna handle inválido (ou recicla o mais antigo se `recycleOldest == true`), **sem `new`/`delete` nem destruição/recriação de entidade**.
  - `step(dt, onHit)`: avança posições e devolve ao `freeList_` ao atingir `life >= maxLife` ou quando `onHit(idx, pos)` retornar `true`.
  - **API simplificada para scripts/gameplay:** `fire(origin, dir, speed, maxLife)` (estilo `pow(...)`).
  - **Fallback CPU obrigatório (Lei 28):** toda simulação/colisão lógica roda no `ProjectilePool` em CPU; quando a renderização GPU-driven estiver ativa, apenas envia a lista compacta de matrizes de projéteis vivos para o `EntityManager` / instancing. Sem GPU, o caminho `SoftRenderer` desenha os mesmos projéteis ativos.

### 2.2 Testes unitários CPU-only (`tests/test_projectile_pool.cpp`)
1. `projectile_reuses_slots_without_alloc`: disparar 10 projéteis, expirar todos, disparar mais 10 → confirma `reused == 10` e `pool.capacity()` constante.
2. `projectile_respects_max_capacity`: pool de limite 4 com 5 disparos → 5º respeita política (`rejected` ou `recycleOldest`).
3. `projectile_hit_recycles_immediately`: `onHit` retornando `true` devolve o slot ao `freeList_` no mesmo `step(dt)`.

---

## 3. Verificadores Finais e Critérios de Aceite
- `python tools/leis/check_laws.py` (`13: 2`, `pioras: 0`).
- `python tools/editor/check_include_cycles.py` (`0 ciclos`).
- `python tools/editor/check_translations.py` (`0 sem traducao` após adicionar aviso de exclusão do `Entity Manager`).
- `python tools/tests/check_engine_invariants.py` (`OK`).
- Todos os testes unitários novos verdes sem GPU.
