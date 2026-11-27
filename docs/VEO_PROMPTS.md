# Veo prompts for character sprites

## THE ONE TEMPLATE — every prompt of every character is built from this, and only this (the user, 2026-11-26: "eu não aguento mais repetir as mesmas regras de prompt")

Fill the two < > fields; copy every other line word for word. Plain text, one prompt per move, no options, no explanation. The reference
image is a frame of the character's own idle stance (see SEAMLESS BY CONSTRUCTION below; 2026-11-27); a character with no idle video yet
uses its `Attachments/StartFrames/<Name>StartWide.png`, and its idle prompt fixes the stance every later move starts and ends in.

```
<LOOP if the move ends where it starts: idle, walk, attack, special, cast><Name> <Move> — <seconds> seconds: <the motion only, see the rules below>. One single <move>, with no additional movements.<LOOP>

Nothing else appears on screen at any moment: no attacker, no other person, no projectile, no arrow, no flash, no spark, no effect.

CRITICAL FRAMING — ABSOLUTE PRIORITY: wide 16:9 landscape, an extreme wide, zoomed-out full-body shot from the first frame. <He/She> occupies no more than 45% of the frame height (a fall: 30–35% standing, with enough floor on both sides for the whole body lying down), centered, with generous empty space on all four sides. <His/Her> whole body and everything <he/she> carries, every weapon tip included, stay fully inside the frame in every frame, at the same size. The camera never moves: no zoom, pan, tracking, cropping, reframing, rotation, or perspective change.

LIGHT AND COLOR — IDENTICAL IN EVERY VIDEO OF EVERY CHARACTER: the same fixed, soft, neutral white studio light (daylight, about 5600 K) evenly from the front and both sides; the face and body exactly as bright as in the reference; true natural colors exactly as in the reference, with no color grading, no tint, no warm or cool cast, no change in saturation or contrast; no colored, magical or glowing light on the character, no rim glow, no dramatic, moody or dark lighting, no flicker. The light and the colors never change from the first frame to the last.

Preserve the supplied reference exactly, maintaining the original design, anatomy, proportions, equipment, and visual details without reinterpretation. Use a plain, evenly illuminated light neutral-gray background and matching floor, with clean photorealistic detail. The background keeps exactly the same brightness and color throughout.

Audio: only <his/her> own sound effects (<the sounds of this move>). No music, soundtrack, narration, or dialogue.
```

The rules for the motion paragraph:
- **SEAMLESS BY CONSTRUCTION — every move joins the idle** (the user, 2026-11-27, on the Armored Lancer's hit react that ended in another
  pose: "your prompt is very much flawed it doesnt even try to create the ilusion of seamless sprites"; "salva tudo"):
  - **The reference image is a frame of the unit's own idle** (its rest / ready stance, saved as `<Name>...Stance-ref.png` in the unit's
    folder), never a portrait still and never the first frame of another move. "Return to the starting stance" alone is not enough: the
    generator returns to whatever the reference shows.
  - **Every move begins in exactly the pose of the reference image, holding still for the first half second**, and **ends in exactly
    that pose, holding perfectly still for the last half second, "so the final moment is identical to the first"**. Write the pose out
    in words (where each hand is, where the weapon is held), not just "the starting stance".
  - **The fall only begins there** (it never comes back: "queda não volta, é morte"): it starts in the reference pose for half a second
    and ends lying completely still for the last two seconds.
  - The feet stay planted and the grip does not change unless the move itself is a step or a grip change.
  - The idle itself: the same reference pose at its first and last moment.
  - Before writing a move, look at the unit's existing videos: which stance do its idle and other moves start and end in? The new move
    starts and ends in the idle's stance.
- **A weapon never morphs**: "The <weapon> stays rigid and keeps exactly the same shape and length the whole time, never bending,
  morphing or changing" in the motion paragraph.
- **A weapon never rises above the head** (the weapon rule skill): "The weapon tip never rises above his shoulders at any moment." in the
  motion paragraph.
- **NO NEGATIVE PROMPTS, EVER** (the user, 2026-11-27: "nao existe negativos, pura e simplesmente não existe negativos e ponto final não
  gastar mais tokens com negativos"): never write a negative prompt, never a "Negative prompt:" block, for any move of any character.
- **RULE NUMBER ONE: NEVER "breathing" / "breathes" / "breath" in any prompt, in the motion or in the audio** (the user, 2026-11-26:
  "não tem ação de respirar, respirar não é uma ação, é natural, você não pede para uma pessoa respirar ... nunca colocar BREATHING NO
  IDLE, é a regra número 1"). Only actions are written.
- **NEVER "death" / "dies" / "dying" / "dead" / "kill" / "killed" in any prompt, in the title, the motion or the audio: the video models
  block the prompt on those words. Always write "fall" / "falls" / "collapses" / "lies still"** (the user, 2026-11-26: "remember the
  models will block the word death you say fall instead ... its very important"). A hit-and-death video is "Hit React and Fall".
- **Only the motion.** Never the costume, the colours, the weapon's side or what the character looks like: the reference carries the design;
  words about it make the generator draw another person.
- **Nothing hits them, nothing appears.** A hit is felt pain ("suddenly feels a sharp pain inside <his/her> body. Nothing touches
  <him/her> and nothing hits <him/her>"); a fall is strength leaving the body. No attacker, no projectile, unless the user asks for one.
- **An archer's IDLE holds no arrow** (the user, 2026-11-26: "NO ARROW NO ARROW ...", "só no idle"): only in the idle prompt, its very
  first words are "NO ARROW. NO ARROW." and its very last words are "NO ARROW. NO ARROW.", and the motion paragraph says "<He/She> has NO
  ARROWS on <his/her> bow or in <his/her> hands".
- **Idle (8 s):** a calm, restrained ACTIVE idle, never standing still: relaxes from the ready stance and lowers the weapon to rest, the
  hands in their usual positions, shifts the weight subtly, scans the surroundings with small natural head movements, smoothly resumes the
  original ready stance; "Calm, restrained active-idle behavior with a perfectly seamless loop."
- **Durations:** idle 8 s; walk right / left 6 s (never 8); walk up and walk down are ONE video of 10 s, 5 s going up (seen from
  behind) then 5 s coming down (seen from the front), like every unit of the game (the user, 2026-11-26: "5 / 5 como todos os personagens
  do jogo"; the cut takes both halves from it); hit 4 s; fall 6 s; turn around 4 s + 2 s still on the back = 6 s; any other short move 4 s.
- **The light and the colors** are only the LIGHT AND COLOR block and the Garam paragraph above, word for word (the user, 2026-11-26: "eu
  não vejo nenhuma uniformização de cores e luzes nesses prompts"): no other word about light or color anywhere in the prompt. A spell's own
  glow is the only exception, and only in a cast / special prompt, described as the effect, never as light on the character.
- **Audio** is only the character's own sounds: no music, narration, voice-over or speech (the sounds are cut from the video).

## THE LIGHT STANDARD — the same in EVERY prompt, for EVERY character, EVERY time (the user, 2026-11-26)

The light and backdrop paragraph is the user's own text from Garam's casting prompt (2026-11-24), word for word, in every prompt of every
character; no other light wording, no light described anywhere else in the prompt, never reworded:

```
Preserve the supplied reference exactly, maintaining the original design, anatomy, proportions, equipment, and visual details without reinterpretation. Use a plain, evenly illuminated light neutral-gray background and matching floor, with clean photorealistic detail. The background keeps exactly the same brightness and color throughout.
```

The move paragraph describes only the motion: never the costume, the weapon's side or the colours (the reference carries the design; words
about it make the generator draw another person).

**An idle is a calm, restrained ACTIVE idle, never standing still** (the user, 2026-11-26: "a menina nem se mexe no idle, isso não é
idle", then his own text for Neera): the character relaxes from the ready stance and lowers the weapon to rest, keeping the hands in their
usual positions, shifts the weight subtly, scans the surroundings with small natural head movements, then smoothly resumes the original
ready stance: "Calm, restrained active-idle behavior with a perfectly seamless loop." No big gestures, nothing drawn or loaded (an archer:
"She has NO ARROWS on her bow or in her hands ... NO ARROWS"), and "keep her entire body, <cloak, weapon and its tips> fully inside the
frame throughout".

## THE PROMPT FORMAT (the user's own, 2026-11-19: "this is a prompt, not what you're shitting out")

Every prompt for a character move is written in THIS format, as plain text, one prompt only, no options and no explanation around it.
It is the user's working template; the long generic block further down (written by Claude on 2026-11-19, never asked for) does NOT apply any more.

```
ZOOM OUT <Move> — <N> seconds: <One short paragraph of the body mechanics of the move, in the order it happens: the torso, the head, the face, the arms, the feet, the cloak or the weapon. It ends by returning to the exact opening stance (or holding the final pose still). "One single <move>, with no additional movements.">

CRITICAL CAMERA AND FRAMING — ABSOLUTE PRIORITY: The camera must remain COMPLETELY STATIONARY throughout the entire animation. ABSOLUTELY NO ZOOM IN, NO ZOOM OUT, NO CAMERA PUSH, NO CAMERA PULLBACK, NO TRACKING, NO CROPPING, AND NO REFRAMING. Maintain exactly the same camera distance, character size, and composition from the first frame to the last. The character must NEVER appear larger or smaller in the frame.

The ENTIRE character, including <head, both feet, hands, full cloak, the whole weapon from tip to end>, must remain COMPLETELY INSIDE THE FRAME AT ALL TIMES. Leave GENEROUS empty space on all four sides, including above the <weapon> and below the boots. Nothing may touch or cross the frame boundaries.

Preserve the supplied reference exactly, maintaining the original design, anatomy, proportions, equipment, and visual details without reinterpretation. Use a plain, evenly illuminated light neutral-gray background and matching floor, with clean photorealistic detail. The background keeps exactly the same brightness and color throughout.

Audio: <the move's sound effects only>. No music or voices.
```

Adapt per character and move (the weapon, the hand, the facing, the costume list). For a fall the wide picture is set in the generator (not in the text) and the
frame paragraph adds: the character stays at the exact CENTER of the picture the whole time, standing, falling and lying down, with generous empty space left and
right of the fallen body (Isolde's fall, 2026-11-20: a vertical picture does not work for a fall).

---

(Older notes below. Written 2026-10-25 from what went wrong with Voss's and Isolde's videos; where they disagree with the format above, the format above wins.)

How to ask Veo for a character's moves so the video → sprite pipeline (`tools/scripts/sprites/video_matte.py` →
`video_sprite.py`) uses every second of them. Written 2026-10-25 from what went wrong with Voss's and Isolde's videos; each
rule says which problem it prevents.

## The same for every video

Put this block in every prompt of a character, word for word, so all their moves match:

```
A single continuous full-screen shot of [CHARACTER DESCRIPTION, identical in every video], standing on a flat, plain medium-grey studio
floor in front of a seamless plain medium-grey studio backdrop that fills the whole picture from edge to edge. Soft, even, neutral studio
lighting from the front and both sides, no colored light, no shadows on the wall. Locked-off static camera at chest height, placed far
enough back that the whole character, from the top of the [STAFF / WEAPON] to the soles of the boots, is always visible, with plenty
of empty grey space above, below and on both sides. The character fills about 80% of the picture's height. One single plain picture:
no borders, no black bars, no letterbox, no inset, no picture-in-picture, no blurred or duplicated copy of the video behind or beside
it, no vignette, no text. No camera movement, no zoom, no cuts. Realistic, photographic, sharp focus, natural colors. Audio: only sound
effects of the character itself and its movement; no narration, no voice-over, no speech, no dialogue, no music, no background ambience.
```

**Never write the words "frame", "framed", "inside the frame" or an aspect ratio such as "9:16" in a prompt** (the user, 2026-11-19): the
generator takes them literally and draws a smaller picture inside the picture (IsoldeHitReacV4: a 1920 × 1080 video with the shot as a
panel in the middle and blurred copies of her at both sides). Say "picture", "screen", "visible", "empty space around her" instead, and
set the aspect ratio (vertical, 9:16) in the generator's own setting, never in the text.

| Rule | Why (what happened) |
|---|---|
| Plain medium-grey backdrop and floor, every video | Isolde's hit was made on a dark stone wall: the cut-out was harder and her light had to be matched by hand. |
| Even neutral light, no colored light | The stone-wall set lit her half a stop darker; every move must look like the same person in the same light. |
| No camera movement, no cuts | Isolde's right walk opens on another shot and cuts at 1 s: that second is lost. |
| Empty space on every side, staff included (said as "always visible", never as "inside the frame") | Isolde's hit sways off the picture's edge, and Voss's fallen staff runs off the left edge: those pixels can't be recovered. |
| No borders / inset / blurred copies, said in the prompt; no "frame" or "9:16" in the text | IsoldeHitReacV4 came out as a 1920 × 1080 video with the shot as a smaller panel and blurred copies of her at the sides: the cut-out would pick up the copies. |
| ~80% of the picture's height, the same in every move | Voss is ~1100 px tall in his idle but only ~610 px in his cast, hit and death (filmed from farther away), so those clips can't be sharper. |
| Audio line: sound effects only, no narration (the user, 2026-11-19) | The game's unit sounds are cut from the videos' own audio; a narrated video can't be used for them. |
| The same description in every video | The costume and the staff must not change between moves. |

Settings (in the generator, not in the prompt): vertical 9:16, 1080 × 1920 when offered (720 × 1280 otherwise), 24 fps, walks 6 s (the user, 2026-11-20: "a walk is never more than 6"; never write 8 s for a walk), idles 8 s, 4 s is enough for a hit.

## Each move

Add one of these after the block above.

**Idle (a loop)**
```
(OLD, DO NOT USE: the idle is THE ONE TEMPLATE's calm, restrained active idle, never breathing, never standing still.)
No turning, no gestures, no steps.
```
Why: the idle is played as a loop. Voss's and Isolde's idles show a jump where the loop restarts because their videos never come back
to the first pose.

**Walk right / walk left (loops)**
```
The character walks in place to the [RIGHT / LEFT] in exact profile view, as if on a treadmill: the body stays in the center of the
picture while the legs and the [STAFF] move in a steady, natural walking rhythm at a constant pace, for the whole video. The character is
already walking at the very first moment and keeps walking until the very last moment, never slowing down, never stopping, never turning
toward the camera.
```
Why: Voss turns toward the camera in the last second of his right walk and stops in the last 2 s of his left walk; Isolde's left walk
spends its first second turning. Only the steady part can be looped.

Always add which hand holds the staff and where that puts it in this direction (the user, 2026-10-26, Isolde: her right walk came out
with the staff in her LEFT hand, held by the far arm while the near arm hung empty, while every other clip has it in her RIGHT, so her
two walks looked like mirror copies):
```
The character holds the [STAFF] in the [RIGHT] hand only, the same hand as in every other video. Walking to the [RIGHT], that hand is the
one nearest the camera: the [STAFF] is held by the near arm, in front of the body. The other arm, on the far side, swings freely and empty.
```
(A right-handed character walking to the right has the staff hand nearest the camera, the staff in front of the body; walking to the
left, the staff hand is on the far side, the staff partly behind the body. A left-handed one the other way round.)

Isolde's walk right (right-handed), the whole prompt:
```
A single continuous full-screen shot of a young woman with long wavy copper-red hair and freckles, wearing a black studded leather
corset with dark leather shoulder guards and bracers, a long tattered black cloak, a tattered dark burgundy skirt and tall black leather
boots, carrying a tall ornate black staff whose head is a dark crescent of curved spikes cradling a red gem, standing on a flat, plain
medium-grey studio floor in front of a seamless plain medium-grey studio backdrop that fills the whole picture from edge to edge. Soft,
even, neutral studio lighting from the front and both sides, no colored light, no shadows on the wall. Locked-off static camera at chest
height, placed far enough back that the whole woman, from the top of her staff to the soles of her boots, is always visible, with plenty
of empty grey space above, below and on both sides. She fills about 80% of the picture's height. One single plain picture: no borders,
no black bars, no letterbox, no inset, no picture-in-picture, no blurred or duplicated copy of the video behind or beside it, no
vignette, no text. No camera movement, no zoom, no cuts. Realistic, photographic, sharp focus, natural colors.
She walks in place to the RIGHT in exact profile view, as if on a treadmill: the body stays in the center of the picture while the legs
and the cloak move in a steady, natural walking rhythm at a constant pace, for the whole video. She holds the staff in her RIGHT hand
only, the same hand as in every other video: walking to the right, her right arm is the one nearest the camera, so she holds the staff
with that near arm, upright in front of her body, planted lightly with each step. Her left arm, on the far side of her body, swings
freely and empty. She is already walking at the very first moment and keeps walking until the very last moment, never slowing down,
never stopping, never turning toward the camera.
```

**Turn to walk (optional, played once before the walk loop)**
```
The character starts in the relaxed idle pose facing the camera, turns smoothly into profile view to the [RIGHT / LEFT] and begins
walking in place, then keeps walking steadily until the end.
```
Why: the turn in Isolde's left walk was the best part of it; as its own video it can start every walk (needs a "walk start" pose in
the game: not built yet).

**Cast, attack, staff counter (played once)**
```
The character starts in the relaxed idle pose, [ACTION: e.g. raises the staff and casts a spell / thrusts the staff forward at an enemy
on the RIGHT side], then returns to exactly the relaxed idle pose and holds still for the last second.
```
Why: a one-shot starts and ends on the idle pose, so the game passes from idle into it and back with no jump. Keep glows and magic
small and close to the character: bright effects crossing the figure confuse the cut-out (Voss's cast lost half its staff), and the game
draws its own 3D spell effects anyway.

**Hit (played once)**
```
The character starts in the relaxed idle pose, is struck hard in the chest by an unseen blow from the RIGHT, staggers back one small
step staying on the same spot of the floor, recovers and returns to exactly the relaxed idle pose, holding still for the last second.
```

**Death / fall (played once, held on the last pose)**
```
The character starts in the relaxed idle pose, is struck by an unseen blow, collapses and falls to the floor, and lies completely still
for the last two seconds. The whole body and the [STAFF] stay fully visible, with empty space around them, while falling and lying down;
the character falls toward the camera side, not sideways.
```
Why: Voss's death is 1204 px wide because he ends up lying across the picture, and Isolde's Hit2Fall lying pose runs off both sides
(2026-11-19); with the empty-space rule the fallen body and staff stay whole.

## After the video

Tell me the move and, if the action does not start at once, the second it starts. Everything else (cut-out, loop point, feet line,
size, the Média / Leve copies) is the pipeline's.
