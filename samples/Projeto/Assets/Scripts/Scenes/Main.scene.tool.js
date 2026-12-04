// Scene code for "Main" - attached to the scene automatically.
// When you press Play, the engine runs this scene's Narrative Controller graph:
//   Assets/Narrative/Main.narr.json
// Triggers: Start (once), Update (every frame), Create (object name). Blocks: SavePoint / LoadPoint.
// Game UI buttons fire a Narrative event with the same name as the button's "Event name".
export function start(scene) {
  scene.runNarrative("Assets/Narrative/Main.narr.json");
}

export function update(scene, dt) {
  // per-frame code for this scene (the script runtime is planned; the graph already runs natively)
}
