// EntityManagerScript - script do Entity Manager (QuickJS). Roda no Play como qualquer script.
// Este e o lugar para o jogo gerenciar as entidades: LODs, impostores e grupos de malhas.
// Edite livremente: o editor nunca sobrescreve este arquivo depois de criado.
// A linha //[visible] acima de uma variavel faz ela aparecer no Inspector do Entity Manager.

//[visible]
let managerEnabled = true;

//[visible]
let checkInterval = 0.5;   // segundos entre cada passada de gerenciamento

let timer = 0;

export function start(obj) {
  timer = 0;
}

export function update(obj, dt) {
  if (!managerEnabled) return;
  timer += dt;
  if (timer < checkInterval) return;
  timer = 0;
  // Aqui vai a gerencia das entidades (trocar LODs, impostores, agrupar malhas).
}

export function OnEventTrigger(obj, name) {
}
