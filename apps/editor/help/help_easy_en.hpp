// Categoria "Easy scripting" da Ajuda: os textos em ingles. O codigo dos exemplos esta em help_easy_code.hpp.
#pragma once
#include "help_easy_code.hpp"
#include "help_types.hpp"

namespace editor {

inline const char* helpEasyStartEn() {
  return joinHelp({R"H(A script is a small text that tells an object what to do. With the easy syntax you write only what the object does.
# Make it work in 5 steps
1. Click an object in the Hierarchy.
2. In the Inspector, open ToolObject Script and press Add Script, then Edit script.
3. Press Copy below and paste over everything in the file.
4. Press Ctrl+S.
5. Press Play. The object walks with W A S D, and the Console shows the hello message.
)H",
easy_code::kFirst,
R"H(You need Visual Studio with C++ installed, because the script becomes real C++ code.
# The three blocks
Every script uses one or more of these. Leave out the ones you do not need.
)H",
easy_code::kSkeleton,
R"H(- ON_START runs once, when the game starts.
- ON_UPDATE(dt) runs every frame. dt is the time since the last frame, in seconds.
- ON_EVENT(ev) runs when a message arrives: a Canvas button, a collision, another script.
# Two words you will use all the time
- me is the object that owns the script. me.x is its position on X.
- dt makes the speed the same on every computer. 5 * dt means 5 meters per second.
# Where to go now
- Want to look up a command? Open "Cheat sheet: every command".
- Want something ready? Open "Ready recipes".
- Something went wrong? Open "Errors and how to fix them".)H"});
}

inline const char* helpEasyAllEn() {
  return joinHelp({R"H(All the commands of the easy syntax on one page. Each category has its own page with examples.
# Blocks
- ON_START { }: once, at the start.
- ON_UPDATE(dt) { }: every frame.
- ON_EVENT(ev) { }: when a message arrives. Compare with if (ev == "open").
# Move
- me.x, me.y, me.z: read or change the position.
- me.pos(): the position as a point. me.position(x, y, z) sets it.
- me.rotation(x, y, z): angles in degrees. me.scale(x, y, z): size.
- moveTowards(from, to, step): goes from one number to another without passing it.
# Physics body
- me.body.move(x, z): walk, keeping the fall.
- me.body.jump(speed): jump, keeping the walk.
- me.body.velocity(x, y, z) and me.body.impulse(x, y, z).
- me.body.grounded(): true when standing on something.
- me.body.velocityX(), velocityY(), velocityZ(): current speed in m/s.
# Player input
- pressed("jump"): the frame it was pressed. held("fire"): while down. released("fire"): the frame it was let go.
- moveX(), moveY(): from -1 to 1. axis("name"): any axis of the Input Map.
- key("Shift"): one key of the keyboard. mouseX(), mouseY(): how far the mouse moved. lockMouse(): first person mouse.
- tapped(): a touch or click on the game.
# Other objects
- obj("Door"): by name. tagged("Enemy"): all with a tag. tagged("Enemy", 0): the first one.
- exists(), hasTag("Enemy"), destroy(), destroy(2).
- color(r, g, b), material("roughness", 0.2f), active = false.
# Messages
- obj("Door").send("open"): to one object. emit("alarm"): to all scripts.
- entered(ev.text) and left(ev.text): who touched and who went away.
# Variables
- game("score"): shared by the whole game, the Canvas and the Narrative.
- my<Enemy>(): variables of this object only.
# Seeing the world
- me.lookAhead(5): what is in front, up to 5 meters.
- me.physics.raycast, sphereCast, boxCast. In 2D: me.physics2D.
# Time and luck
- Timer: start(3), done(), running(). cooldown("shot", 0.3f): lets it pass only every 0.3 seconds.
- random(1, 6): a number in the range.
# Screen, sound and effects
- show("Hud"), hide("Hud"), text("Hud", "Title", "Hello").
- play("coin"): a sound. particles("Smoke"), particles("Smoke", false).
- obj("Main Camera").zoom(4): scope. fov(70): field of view. obj("Rifle").layer("Weapon"): changes the render layer.
# Animation, cars and ragdolls
- me.sprite.play("run"), me.sprite.flip, me.sprite.speed.
- me.vehicle.drive(throttle, steer, brake), me.vehicle.speed().
- me.ragdoll.trigger(), me.joint.motor(90).
# Scenes
- changeSceneOnLoad("Level2"), loadScene("Level2"), sceneProgress(), sceneReady().
# Finding problems
- print("life", 3, me.pos()): a line in the Console.)H"});
}

inline const char* helpEasyMoveEn() {
  return joinHelp({R"H(There are two ways to move. Choose by looking at the object: does it have a physics body?
# Without physics: change the position
Good for doors, platforms, cameras and simple games. The object goes through walls.
)H",
easy_code::kMove,
R"H(# With physics: ask the body
Good for players and enemies that must stop at walls and fall. The object needs a Dynamic body.
)H",
easy_code::kBody,
R"H(- move changes only X and Z, so gravity keeps working.
- jump changes only Y, so the walk keeps working. Both can be used in the same frame.
- grounded() stops the player from jumping in the air.
# Push and read the speed
)H",
easy_code::kBodyPush,
R"H(- impulse is one push, like a kick. Use it once, not every frame.
- velocity(x, y, z) sets the three speeds at once.
# Slide to a place
)H",
easy_code::kGoTo,
R"H(moveTowards never passes the target, so the object stops exactly there.
# Good to know
- Forward is -Z. That is why the examples use -moveY() on Z.
- Rotation is in degrees: me.rotation(0, 90, 0) turns to the left.
- Always multiply by dt when you add to the position. With body.move do not multiply: it is already a speed.)H"});
}

inline const char* helpEasyInputEn() {
  return joinHelp({R"H(# Prefer actions to keys
An action is a name, like jump. The Input Map says which key, gamepad button or screen button does it. Change it in Window > Input Map and the script stays the same.
)H",
easy_code::kInput,
R"H(- pressed: only the frame it goes down. Use it for jumping and menus.
- held: all the time it is down. Use it for running and automatic fire.
- released: only the frame it goes up. Use it for charging a shot.
- key: reads one key of the keyboard, all the time it is down.
# Walking
moveX() and moveY() join W A S D, the arrows and the stick. They go from -1 to 1, and a light push on the stick gives a small number.
# Mouse
)H",
easy_code::kMouse,
R"H(mouseX() is how much the mouse moved in this frame. Do not multiply it by dt.
lockMouse() in ON_START hides the cursor and lets the mouse move without a limit: use it in first person games. Esc frees the mouse, and a click on the game takes it back. lockMouse(false) frees it by code, for a menu.
# Touch and click
)H",
easy_code::kTouch,
R"H(x and y go from 0 to 1. The corner (0, 0) is at the top left. Touches on Canvas buttons do not count here.
# Key names
Letters and numbers ("E", "1"), "Space", "Enter", "Shift", "Ctrl", "Escape", "Up", "Down", "Left", "Right" and "F1" to "F12". Mouse buttons: "Mouse0" is left, "Mouse1" is the middle, "Mouse2" is right.)H"});
}

inline const char* helpEasyObjectsEn() {
  return joinHelp({R"H(# By name
)H",
easy_code::kObjects,
R"H(The name must be the same as in the Hierarchy, with the same capital letters.
Ask exists() when the object may be gone. For an object that does not exist, pos() gives (0, 0, 0).
# Many at once, by tag
)H",
easy_code::kTagged,
R"H(Give the tag in the Inspector. Objects that are turned off are skipped.
To take only one, use tagged("Enemy", 0). It is false when there is none.
# Make copies while the game runs
)H",
easy_code::kSpawn,
R"H(Keep one Enemy in the scene, turned off. It is the mold. Each spawn makes a new one, already turned on.
spawn("Enemy") puts it where the mold is. spawn("Enemy", {x, y, z}) chooses the place.
You can command the copy right away: spawn("Enemy").send("angry").
# The parts of an object
)H",
easy_code::kChild,
R"H(child looks only inside this object, at any level. So 400 copies can all have a Shield.
It is false when there is no part with that name.
# Change the look
)H",
easy_code::kLook,
R"H(- color uses numbers from 0 to 1: red, green, blue.
- material changes a number of the material, like roughness or metallic.
# Turn off, or remove
- active = false hides the object and stops it. active = true brings it back.
- destroy() removes it until the end of Play. destroy(2) waits 2 seconds.
# Good to know
- Commands are applied after the script, in the same frame. If you move an object and read pos() on the next line, you still get the old place.
- Create the Object inside the block and use it there. Do not keep it in a static variable.)H"});
}

inline const char* helpEasyEventsEn() {
  return joinHelp({R"H(An event is a short message, like "open". One object sends it, another one reacts.
# React
)H",
easy_code::kEvents,
R"H(# Send
)H",
easy_code::kSend,
R"H(- send goes to one object. You can also use a tag: obj("tag:Enemy").send("run").
- emit goes to every script in the scene.
# Collisions are events too
)H",
easy_code::kTouching,
R"H(The object needs a body, and the one that touches it also does. To make an area that does not block, tick Trigger on the body.
# Who else can send events
- A Canvas button: write the event name in the button. The script gets it in ON_EVENT.
- The Narrative Controller: the Emit block. Leave target empty for everyone, or write the name of one object.
- The scene change: "scene_leaving" arrives before the scene goes away.
# From the script to the Narrative
Use send or emit. A Trigger block with the same event name starts running.
# Good to know
- An event name can have up to 64 characters.
- Do not answer an event with emit of the same event: it would never end.)H"});
}

inline const char* helpEasyVarsEn() {
  return joinHelp({R"H(Choose by asking: who needs this number?
# The whole game: game("name")
)H",
easy_code::kGameVars,
R"H(- The Canvas shows it: write {score} in a text.
- The Narrative reads and changes the same variable.
- It starts at 0 if nobody gave it a value.
- You can use =, += and -=.
# Only this object: my<Name>()
)H",
easy_code::kMyVars,
R"H(Each enemy has its own life, even when 100 enemies use the same script. The values go back to the start at each Play.
# Which one should I use?
- Score, money, player life, level: game.
- Enemy life, a timer, the angle of a turret: my.
- Do not use static for this: one static variable is shared by all objects with the script.)H"});
}

inline const char* helpEasySeeEn() {
  return joinHelp({R"H(A ray is an invisible line. It tells you the first thing it hits.
# What is in front of me?
)H",
easy_code::kAhead,
R"H(- hit is false when the way is free.
- hit.is("Player") looks at the tag. hit.other is the object, ready to receive commands.
- hit.distance, hit.point and hit.normal say how far, where, and which way the surface points.
# In any direction
)H",
easy_code::kCasts,
R"H(- The direction is a point: {0, -1, 0} is down, {1, 0, 0} is right.
- sphereCast sends a ball instead of a line. It does not slip through small gaps.
- boxCast sends a box.
- In 2D games use me.physics2D with raycast, circleCast and boxCast.
# Good to know
- Only objects with a physics body are seen.
- A long ray costs more than a short one. Use the distance you need.
- For someone who touches you, use the collision events, on the events page.)H"});
}

inline const char* helpEasyTimeEn() {
  return joinHelp({R"H(# Cooldown: do not repeat too fast
)H",
easy_code::kCooldown,
R"H(cooldown is true when it is allowed, and starts counting again by itself. Each object counts on its own.
Put it last in the if. If it comes first, it starts counting even when the button is not pressed.
One object can use up to 16 different names.
# Timer: something later
)H",
easy_code::kTimer,
R"H(- start(3) begins to count 3 seconds.
- done() is true only once, when the time is over.
- running() says if it is still counting.
# Luck
)H",
easy_code::kRandom,
R"H(random(1, 6) gives a number with decimals between 1 and 6.
# Smooth movement
moveTowards(from, to, step) walks a little each frame. Use speed * dt as the step.)H"});
}

inline const char* helpEasyScreenEn() {
  return joinHelp({R"H(# Canvas
)H",
easy_code::kCanvas,
R"H(- show and hide use the name of the Canvas object.
- text changes one element: Canvas, element and the new text.
- For numbers you do not need text. Write {score} in the element and use game("score").
# Reticle (crosshair)
)H",
easy_code::kReticle,
R"H(- One Reticle element holds a list of crosshairs. Make them in the Inspector and give each one a name.
- setReticle(canvas, element, name) picks one of the list.
- reticleShot opens it for a moment. aimReticle closes it while the player aims.
- For split screen, use one Canvas for each camera, each with its own Reticle.
# Sound and particles
)H",
easy_code::kSound,
R"H(- play("boom") plays Assets/Sounds/boom.wav. For another place or type, write it all: play("Assets/Music/boss.ogg").
- me.sound.play() plays the Audio Source of the object, with its position in the scene.
- particles turns a particle object on or off by its name.
# Life bar
Make a Bar in the Canvas. In Variable write life, and in Full at write 3. When the script changes game("life"), the bar follows.)H"});
}

inline const char* helpEasyAnimEn() {
  return joinHelp({R"H(# Scope and first person weapon
)H",
easy_code::kScope,
R"H(- zoom(4) makes the image 4 times bigger. zoom(1) goes back to normal. Far things show more detail.
- fov(70) changes the field of view of the camera, in degrees.
- layer("Weapon") puts the object and its children in a render layer. In the Inspector, turn on "In front of the scene" for that layer: the weapon no longer goes into the wall.
- Everything goes back to normal when you press Stop.
# 2D animation
)H",
easy_code::kSprite,
R"H(- play can be called every frame. It starts again only when the clip changes.
- restart("attack") starts from the beginning.
- playing("run") says if that clip is running. speed = 2 makes it twice as fast.
# Car
)H",
easy_code::kCar,
R"H(- drive takes throttle, steer and brake. Throttle and steer go from -1 to 1.
- speed() is in meters per second. Times 3.6 it becomes km/h.
- For planes, use me.vehicle.fly(throttle, pitch, roll, yaw).
# Ragdoll
)H",
easy_code::kRagdoll,
R"H(# Hinge with motor
me.joint.motor(90) turns the joint at 90 degrees per second. Zero stops it.
These commands need the component on the object: Sprite, Vehicle, Ragdoll or Joint.)H"});
}

inline const char* helpEasyScenesEn() {
  return joinHelp({easy_code::kScene,
R"H(The fade is optional. Without it, the change is direct.
# Get the next one ready
)H",
easy_code::kSceneWait,
R"H(- loadScene only prepares, in the background. The game goes on.
- sceneProgress() goes from 0 to 1. sceneReady() is true when it is ready.
- changeSceneOnLoad() with nothing inside goes to the scene that was prepared.
Pictures, music and minigames during the load are in "Change scenes, loading screens and minigames".)H"});
}

inline const char* helpEasyRecipesEn() {
  return joinHelp({R"H(Copy, paste and change the numbers. Each recipe says what the scene needs.
# Player that walks and jumps
Object with a Dynamic body. Needs the sound Assets/Sounds/jump.wav.
)H",
easy_code::kPlayer,
R"H(# Coin
Object with a body and Trigger ticked. The player needs the tag Player.
)H",
easy_code::kCoin,
R"H(# Enemy that chases
Any object. The player must be called Player. It sends "hurt" when it is close, and the player above loses one life.
)H",
easy_code::kChase,
R"H(This enemy walks in a straight line. To go around walls, use the AI components.
# Door that opens by itself
Any object. It goes up 3 meters when Player is near.
)H",
easy_code::kDoor,
R"H(# Countdown
Any object. Write {time} in a Canvas text.
)H",
easy_code::kCountdown,
R"H(# Shooting
See the cooldown example on the time page. It hits at once, like a laser.)H"});
}

inline const char* helpEasyErrorsEn() {
  return joinHelp({R"H(# How to find the problem
1. Open the Console. An error shows the file and the line. Start with the first one.
2. Put print in the place you doubt: print("here", me.pos()).
3. Press Play and look: did the line appear? With which numbers?
# The script does not compile
- Missing the first line: #include "tool/core/easy.hpp".
- Missing ; at the end of a line, or a } to close a block.
- Text needs double quotes: "Door", not 'Door'.
- To compare, use two equal signs: ev == "open". One sign changes the value.
# It compiles, but nothing happens
- Is the script on the object? Is it turned on in the Inspector?
- Is the name the same as in the Hierarchy, with the same capital letters?
- pressed("shoot") needs an action called shoot in the Input Map.
- body.move and body.jump need a Dynamic body.
- entered needs a body on the two objects.
# It moves in a strange way
- Different speed on each computer: you forgot dt.
- Very slow with body.move: remove dt, it is already a speed.
- Goes through walls: use body.move instead of me.x.
- All enemies lose life together: use my instead of static or game.
# The easy syntax and the full one
Both work in the same file. The full one uses tool::Object and ctx, and is in "Script API (C++)". The easy one costs the same: each word calls the engine directly.
In ON_UPDATE, dt is never more than 0.05. A slow frame does not make objects jump far.)H"});
}

}  // namespace editor
