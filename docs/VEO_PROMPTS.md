# Veo prompts for character sprites

## RULES FOR LIFE — read first, they win over everything below (the user, 2026-11-28: "RULES FOR LIFE !!! SAVE IT ALL")

Learned the hard way on the Carnivorous Plant's attack and poison (an hour of rewrites, about 10,000 credits burned):

0. **NEVER CHANGE THE ORIGINAL ACTION OF ANY PROMPT OR SCENE** (the user, 2026-11-30, pasted ~150 times: "NEVER CHANGE THE ACTION OF
   ANY PROMPT OR SCENE NEVER NEVER NEVR"). His action sentences are kept word for word in every new prompt built from them (the wolves'
   Claw Attack and Bite paragraphs: right front paw, as written); only a duration or a colour he names changes. Never call a video bad
   from a number: look at the frames side by side first (`frame_zero_check.py` writes the picture).
0b. **EVERY CAST IS GATHER AND RELEASE, INSIDE THE PICTURE** (the user, 2026-11-30: "stop making these animations where they cast
   something outside of the frame, its gather and release always i hate these effects getting cut in the middle"): the power gathers
   at its source (hands, staff orb, muzzle) and is released right there in a burst that flares and fades around the caster; never a
   beam, blast or projectile travelling away out of the picture. Why: "like this i can thrown whatever i want in 3D it doesnt matter,
   if you do that shit bolt garbage i cant do anything else of that animation but a shit bolt spell": one gather-and-release cast
   serves every spell, because the game's 3D effects do the throwing; a baked bolt ties the animation to one spell.
1. **A fix changes only what he names.** He pastes his prompt and points at one thing ("eu só queria NO CLAW"): take HIS text, change
   only those words, give it back whole, in a code block (the chat reflows plain text: "mudou totalmente a formatação e palavras").
   Never rewrite the action, never swap the template, never vary the wording between tries ("você já estragou o modelo para sempre, ele
   tá tão confuso com tantas descrições variadas").
2. **His format, never deviate** ("ESSE É O FORMATO, NUNCA DESVIAR DO FORMATO"): `<Move> — <N> seconds: <action>. One single <move>, with
   no additional movements.` / the `CRITICAL CAMERA AND FRAMING — ABSOLUTE PRIORITY` block word for word / `The ENTIRE <unit>, including
   ..., must remain COMPLETELY INSIDE THE FRAME AT ALL TIMES ... Nothing may touch or cross the frame boundaries.` / `Preserve its exact
   design ... Plain, evenly lit LIGHT NEUTRAL-GRAY background with a matching floor. Fixed studio lighting.` / `Audio: ... only. No music
   or voices.` (the PROMPT FORMAT section below).
3. **ONE MOVE PER VIDEO, from 2026-11-29 on** (the user: "all moves need to be separated from now on or else they dont return to
   frame zero"): every move (attack, special, cast, defence, hit, emote, turn...) is its own prompt and its own video, starting and
   ending in the reference pose; never two moves in one prompt. (Older, replaced: "Two moves in one video = one prompt, 4 seconds + 4
   seconds".) The walk combos of rule 11 are not changed by this until he says so.
4. **Every ATTACK is always aggressive and violent, full of fury, for every unit** ("ATT IS ALWAYS AGGRESSIVE AND VIOLENT, NEVER DO ATT
   ANIMATIONS THAT ARE JANKY, NO FURY"). **Monsters are AGGRESSIVE in everything** ("STOP MAKING THEM NON AGGRESSIVE", "EVERYTHING MUST BE AGGRESSIVE"): the wind-up, the
   strike, the return and the effect are savage from the first moment to the last. Never soft limits ("close to the body", "never reaching
   far", "compact", "gently", "settles", "no wider than ..."): the frame block alone keeps it inside the picture.
5. **Strikes, not swings** ("NO MORE SHITTY SWINGS", "JUST WHIP", "WHIP WITH THE TENTACLES"): a whip cracks and strikes; nothing sweeps
   lazily to the sides, nothing turns in slow circles ("ficam dando voltinha, não é um ataque"). No "like spears".
6. **The effect is big** ("EVEN THE MIST WAS NERFED", "A SHITLOAD OF MIST"): a spell's cloud / mist is huge and violent, and it comes
   from where the creature makes it (the plant: out of its pods at the top; never from its base: "sai da bunda dela").
7. **NOTHING that is not in the reference image** ("DON'T CREATE ANYTHING THAT IS NOT IN THE IMAGE"): no part, no shape, no colour,
   no glow, no prop, no effect beyond the move he asked for. **Never invent a body part or an action** ("there are no claws", "SEM GARRAS SÃO TENTÁCULOS", "why this fucking action" about
   "tentacles writhe"): only what the reference shows and what he asked.
8. **No glow, no fire, no colour change on a creature that isn't light or fire** ("you made her glow red, she is weak to fire, a plant
   using fire?"; "SEM MUDAR DE COR, SEM CRIAR NADA"): never "inner glow" in a cast; the template's "no colored, magical or glowing light
   on the character" stays.
9. Never "death" / "dies" / "dead" / "kill": "fall", "collapses", "lies still" (the models block the prompt).
10. **In EVERY prompt (the user, same day: "para todos, assim fica seamless forever"), except the fall, which never comes back: this exact wording works with the video models** (the user, 2026-11-28: "this is an important
    detail we must try on our Veo prompts, using this exact wording works for video models"): "... in place the same way, **with the
    first and last frame matched so it loops seamlessly**." His example, word for word: "On it: this angle, floating forward in place
    the same way, with the first and last frame matched so it loops seamlessly."
10. **A hit react never says "hit"** ("takes a hit is guaranteed projectile every single time", 2026-11-28): no "hit", "takes a hit",
   "struck", "impact", "blow", attacker, weapon, arrow or projectile anywhere in the prompt, the title included, and no "no projectile"
   line either (naming it draws it). The move is titled "Recoil"; the motion is only the body's own sudden flinch, stagger and recovery
   back into exactly the reference stance, the last frame identical to the first.
11. **NO TURN SENTENCE IN THE MIDDLE OF A WALK COMBO EITHER (the user, 2026-11-29, later the same day, Neera's Left and Right with
   "then she turns to face the right side of the frame and, for the last five seconds, walks right": "essa virada que voce botou no meio
   do walk também fudeu tudo da um glitch medonho no arco"). The halves are joined as in the Garam Werewolf model: "...; then, for the
   last five seconds, she walks in place toward the RIGHT side of the picture, ...". This wins over the turn-at-the-switch part below.**
   **NO WALK EVER BEGINS WITH A TURN (the user, 2026-11-29, in capitals: "NENHUM ANDAR COMEÇA VIRANDO"): this wins over the rest of this rule; a walk video starts already walking, never turning; in a combo (left and right, up and down) the turn stays only at the switch in the middle ("then he turns to face the right side of the frame and, for the last five seconds, walks right"): without it the model walks one way for the whole video (the user, same day: "what the fuck you made a 10 seconds only LEFT").** (Older:) **THE WALK STANDARD: walks are combos where he TURNS, never a cut to the other angle** (the user, 2026-11-28, Salazar V2: "that
   thing when he turned around instead of cutting to the other angle was amazing"; "you need to save it as the new standard for walk
   prompts"). Every walk prompt is a combo, 10 seconds, 5 + 5, in place: Walk Up and Down (first half "he turns his back to the camera and
   walks away from us in place, seen fully from behind", second half "he turns to face the camera and walks toward us in place, seen fully
   from the front") and Walk Left and Right (first half "he turns to face the left side of the frame, seen in full side profile, and walks
   left in place", second half "he turns to face the right side of the frame, seen in full side profile, and walks right in place"). Each
   half opens with "he turns to face ...", so the video shows the turn; "He stays in the same spot in the frame the whole time." The
   Salazar V2 walk prompts (2026-11-28) are the model, in THE PROMPT FORMAT below.
12. **THE BACKGROUND CONTRASTS WITH THE CHARACTER AND NEVER CHANGES** (the user, 2026-11-30, after the Grok Apparition: a pale ghost on a
   white wall that changed brightness inside the videos; "então tenho que usar contrastes escuro no claro e claro no escuro para
   facilitar ?" - "precisa adicionar isso aos prompts, o grok é no geral bem mais instável"). The cut-out separates the figure from the
   wall by their difference: a pale character on white or a dark one on dark loses its hair, tatters and edges. The background sentence of
   the Preserve paragraph is chosen by the character, the same one in every video of that unit:
   - **a light or pale character** (white / grey clothes, pale skin, a ghost): `Use a plain, evenly illuminated medium-dark neutral-gray
     background and matching floor, clearly darker than the character, with clean photorealistic detail.`
   - **a dark character** (black / dark armour, robes, fur): `Use a plain, evenly illuminated light neutral-gray background and matching
     floor, clearly lighter than the character, with clean photorealistic detail.`
   and, for every character, in place of "The background keeps exactly the same brightness and color throughout.": `The background keeps
   exactly the same brightness and color from the first frame to the last: it never turns white, never brightens, never darkens and never
   changes color.` (Grok especially: it filmed on white and changed the wall's brightness in the attack, the fall and the up / down.)

13. **THE WAITING LOOP, NEVER "IDLE" — the most important loop a character has** (the user, 2026-12-02, pasted about a hundred times,
   after five Voss prompts that came out too quiet, then deranged, then with a face in his hood, then "planted", then boring again: "ITS
   WAITING LOOP !!!!! THE MOST IMPORTANT LOOP THE CHARACTER HAS !!! NOT IDLE !!!!! NOT BORING NOT IDLE NOT BREATHING NOT IDLE NOT
   BORING !!!"). **This wins over every "idle" line below** (the "calm, restrained active idle", "relaxes ... lowers the weapon to rest").
   - The prompt is titled `<Name> Waiting Loop` (6 s) and never says idle, rest, calm, restrained, relaxed or breathing: those words make
     the model film a character just standing.
   - It is a scene of real action that shows the character's power, ready for battle, never frantic (Voss: he draws himself up tall as his
     hood turns, strikes the staff's foot on the floor, sweeps the free arm out and closes it into a fist). **Never swinging or twirling the
     weapon around** (the user, 2026-12-02: "whats the fuck swingg staff around like a big dick"): the weapon stays in the hand as in the
     reference; a strike on the floor is the most it does.
     **No magic, energy, glow or effect in it, ever** (the user, 2026-12-02: "you will fuck up the idle with a casting in the middle"):
     an effect there reads as a cast; only the body, the weapon and the clothes move. Too much (heavy shifting, rolling shoulders, flexing fingers all at once) reads "deranged".
   - It **starts** in the reference pose (its first frame is the unit's frame 0) but **never returns to it** (the user, 2026-12-02: "he
     doesnt have to return to zero because we ping pong it sucks when it returns to zero"): the game plays it back and forth (ping-pong),
     so it needs no seam. No "flows back into the pose", no "ends in exactly the pose", no loop wording of rule 10, no LOOP markers; he
     keeps moving to the very last moment. It closes "A powerful waiting loop full of action, ready for battle. One single waiting loop,
     with no additional movements."
   - A faceless character (a hood, a helmet): never "looking", "gaze", "eyes" or "face" (Voss came out with a face); the head moves as
     "his hood turns", with "the inside of his hood staying pitch black exactly as in the reference image".
   - In the game files the pose keeps its name (idle / base); only the prompt wording is the waiting loop.

14. **NEVER DESCRIBE THE CHARACTER, IN ANY WAY** (the user, 2026-12-02, after Voss came out with a pointed hood, a face in it, a
   different staff: "so its you who fucked every single motion with that shit ... nevr freaking describe the character in any way shape or
   form or else it will deform"). Every word about the character's body, clothes or gear (hood, robe, cloak, chains, orb, the staff's
   head, armour, fur, tentacles) makes the model redraw that part its own way. The motion paragraph says only "he / she / it", the body
   moving (legs, arms, hands, shoulders, head, torso, weight) and "what he holds", "everything he holds stays exactly as in the reference
   image". The reference picture alone is the design. The move's own name stays as he named it ("Staff Counter"). Audio: "his movement and
   footsteps, and the sounds of what he wears and carries". This wins over every older line that names a part (the template's "full cloak,
   the whole weapon from tip to end", "the staff stays rigid").

15. **LIGHT MUST STAY CONSTANT THROUGH EVERY FRAME** (the user, 2026-12-03, Isolde Up and Down: "a luz vai mudando a cada frame ... precisa botar nos prompts para não ter mudança de luz"). Use the complete LIGHT AND COLOR paragraph below, including locked exposure, white balance, intensity, direction and color temperature, word for word. Keep this rule in the lighting block; never add clothing descriptions or change the requested action.

## THE FRAME ZERO SYSTEM — how every unit's videos are made to join (the user, 2026-11-29: "lets mark down the frame zero system for future prompting and sprite building")

Proved on Garam the same night: his new Idle (GaramIdleV2), Emote, Great Slash and Shield Bash V2 all open and close on the same frame
(every join at or under ~1.3x a normal frame step; `tools/scripts/sprites/frame_zero_check.py`). The game restarts an MC's idle at its
frame 0 after every move (`idleFromZero`, every MC but Kael), so every move must leave from that frame and come back to it.

1. **Frame 0 of the idle is the unit's anchor.** It is the stance every video of the unit starts in and ends in. The idle is made first
   (or the one in use is checked first); every later video is made from that same stance.
   **Never write the words "frame zero" in a prompt** (the user, 2026-12-02: "dont say fram zero on promot he doesnt get iot"): the video
   model does not know the term. The prompt says only "the pose of the reference image"; "frame zero" is our word for the cut and the
   check, never the model's.
2. **The reference picture of every move is that stance** (the same picture for the whole batch, so all the videos share the framing).
3. **One move per video** (rule 3): never two moves in one prompt; the second half of a combo starts wherever the first ended.
4. **NO FRAME ZERO FOR THE WALKS** (the user, 2026-11-30: "there is no frame zero for left and right or up and down"): a walk (Left and
   Right, Up and Down) never says "begins / ends in exactly the pose of the reference image" (the frontal stance makes the model turn and
   flip sides): its action is the Garam Werewolf walk model (docs/GARAM_WEREWOLF_PROMPTS.md, GaramWolfLeftandRight), no turn sentence,
   and **NO TURNING** (the user, same day: "I dont want her turning ... I want clean 5 seconds to one side and to another"): "from the very
   first frame she is already in full side profile facing the LEFT side ... then the shot cuts straight to her already in full side profile
   facing the RIGHT side ... She does not turn around at any moment." (docs/APPARITION_PROMPTS.md, 6 and 7).
   **Every other prompt but the fall says it**, word for word (rule 10): "... in place the same way, with the first and last frame matched so
   it loops seamlessly." The motion paragraph starts "from the pose of the reference image" and ends "flows back into the pose of the
   reference image".
5. **(The prompt is the WAITING LOOP, rule 13: never "idle", never boring.)** **The idle keeps the unit's own idle motion.** A new idle is the old idle's motion done from the anchor stance, active, never a quiet
   stand (the user, Garam: "he is too quiet on this idle i said make the same motion as the original"): Garam's lifts the axe upright to
   his shoulder, looks to both sides, lowers it. The weapon may come to the shoulder; it never rises above the head.
6. **Every video he adds is checked before he goes on** (the user: "please make sure they are a frame 0 match with his idle before I
   continue"): `python -I tools/scripts/sprites/frame_zero_check.py <idle> <new videos>`: its last frame against its first, its first
   and last against the idle's frame 0, each told as a multiple of a normal frame step; about 1.3x or less passes. Tell him the numbers
   and which ones do not match, before anything is cut.

## THE ONE TEMPLATE — every prompt of every character is built from this, and only this (the user, 2026-11-26: "eu não aguento mais repetir as mesmas regras de prompt")

Fill the two < > fields; copy every other line word for word. Plain text, one prompt per move, no options, no explanation. The reference
image is a frame of the character's own idle stance (see SEAMLESS BY CONSTRUCTION below; 2026-11-27); a character with no idle video yet
uses its `Attachments/StartFrames/<Name>StartWide.png`, and its idle prompt fixes the stance every later move starts and ends in.

```
<LOOP if the move ends where it starts: idle, walk, attack, special, cast><Name> <Move> — <seconds> seconds: <the motion only, see the rules below>. One single <move>, with no additional movements.<LOOP>

Nothing else appears on screen at any moment: no attacker, no other person, no projectile, no arrow, no flash, no spark, no effect.

CRITICAL FRAMING — ABSOLUTE PRIORITY: wide 16:9 landscape, an extreme wide, zoomed-out full-body shot from the first frame. <He/She> occupies no more than 45% of the frame height (a fall: 30–35% standing, with enough floor on both sides for the whole body lying down), centered, with generous empty space on all four sides. <His/Her> whole body and everything <he/she> carries, every weapon tip included, stay fully inside the frame in every frame, at the same size. The camera never moves: no zoom, pan, tracking, cropping, reframing, rotation, or perspective change.

LIGHT AND COLOR — IDENTICAL IN EVERY VIDEO OF EVERY CHARACTER: the same fixed, soft, neutral white studio light (daylight, about 5600 K) evenly from the front and both sides; the face and body exactly as bright as in the reference; true natural colors exactly as in the reference, with no color grading, no tint, no warm or cool cast, no change in saturation or contrast; no colored, magical or glowing light on the character, no rim glow, no dramatic, moody or dark lighting, no flicker. The light and the colors never change from the first frame to the last. Lock exposure, white balance, light intensity, light direction and color temperature for the entire shot. No automatic exposure adjustments, relighting, brightness pulses, moving light sources or frame-to-frame changes in illumination.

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
- **(REPLACED by RULES FOR LIFE 13, the WAITING LOOP: never "idle", never calm or restrained; only the 6 s stays.)** **Idle (6 s, ALWAYS; the user, 2026-11-29: "IDLE IS ALWAYS 6 seconds"):** a calm, restrained ACTIVE idle, never standing still: relaxes from the ready stance and lowers the weapon to rest, the
  hands in their usual positions, shifts the weight subtly, scans the surroundings with small natural head movements, smoothly resumes the
  original ready stance; "Calm, restrained active-idle behavior with a perfectly seamless loop."
- **The 3/4 walk is ONLY 6 s, never 10, NEVER A COMBO** (the user, 2026-11-29: "34 is only 6 seconds never 10"; after an agent wrote
  a 3/4 "left and right" combo and the video turned round in the middle: "porque 34 em combo meu deus do ceu ???? combo de que ????"):
  one direction (toward the camera and to the left, seen in three-quarter view), already walking at the first moment, no turn, no
  second half. Combos are only Left and Right, and Up and Down.
  **THE DEFAULT 3/4 WALK PROMPT — the same text for ANY unit, pasted as it is, nothing to fill in** (the user, 2026-12-02: "3/4 walk for
  the skeletton man, make it default for any creature"; "I said make a default prompt i could use on any units walking 34"): no name, "the
  character" / "it", the background contrast of rule 12 said for both cases, the reference picture decides the unit.
  ```
  LOOP Walk 3/4 Left — 6 seconds: from the very first frame the character is already seen in three-quarter view, facing toward the camera and the lower left of the picture, and it walks in place in that direction, as if on a treadmill: its body stays in the center of the picture while its legs and arms move in a steady, heavy, natural walking rhythm at a constant pace, anything it carries held exactly as in the reference image. It does not turn around at any moment. It is already walking at the first moment and keeps walking to the last moment, never slowing down and never stopping, walking in place the same way, with the first and last frame matched so it loops seamlessly. Anything it carries stays rigid and keeps exactly the same shape and length the whole time, never bending, morphing or changing, and it is never lifted higher than in the reference image. One single walk, with no additional movements. LOOP

  Nothing else appears on screen at any moment: no attacker, no other person, no projectile, no arrow, no flash, no spark, no effect.

  CRITICAL FRAMING — ABSOLUTE PRIORITY: wide 16:9 landscape, an extreme wide, zoomed-out full-body shot from the first frame. The character occupies no more than 45% of the frame height, centered, with generous empty space on all four sides. Its whole body and anything it carries, every tip and edge included, stay fully inside the frame in every frame, at the same size. The camera never moves: no zoom, pan, tracking, cropping, reframing, rotation, or perspective change.

  LIGHT AND COLOR — IDENTICAL IN EVERY VIDEO OF EVERY CHARACTER: the same fixed, soft, neutral white studio light (daylight, about 5600 K) evenly from the front and both sides; the face and body exactly as bright as in the reference; true natural colors exactly as in the reference, with no color grading, no tint, no warm or cool cast, no change in saturation or contrast; no colored, magical or glowing light on the character, no rim glow, no dramatic, moody or dark lighting, no flicker. The light and the colors never change from the first frame to the last. Lock exposure, white balance, light intensity, light direction and color temperature for the entire shot. No automatic exposure adjustments, relighting, brightness pulses, moving light sources or frame-to-frame changes in illumination.

  Preserve the supplied reference exactly, maintaining the original design, anatomy, proportions, equipment, and visual details without reinterpretation. Use a plain, evenly illuminated neutral-gray background and matching floor in a shade that contrasts clearly with the character: medium-dark gray if the character is pale or light, light gray if the character is dark, with clean photorealistic detail. The background keeps exactly the same brightness and color from the first frame to the last: it never turns white, never brightens, never darkens and never changes color.

  Audio: only the character's own sound effects (its footsteps on the floor and the sounds of what it wears and carries). No music, soundtrack, narration, or dialogue.
  ```
- **Every attack is 4 seconds, never 5** (the user, 2026-11-30, the wolves' claw and bite: "the action on this one was 10 times better,
  make all ATTs 4 seconds instead of 5"); a combo he asks at its own length (Garam's and the wolves' combos: 6 s).
- **Durations:** idle 6 s, always; walks: see RULES FOR LIFE 11 (since 2026-11-28 left + right is ONE video of 10 s, 5 s + 5 s, with the turn); walk up and walk down are ONE video of 10 s, 5 s going up (seen from
  behind) then 5 s coming down (seen from the front), like every unit of the game (the user, 2026-11-26: "5 / 5 como todos os personagens
  do jogo"; the cut takes both halves from it); hit 4 s; fall 6 s; TWO turn-arounds, both kept (the user, 2026-11-28, Salazar V2: "I may or may not need both types so its not wasted", "lets make the
  distinction Turn around for Casting and Turn Around for Depth Mechanics"): **Turn Around for Casting**, 6 s, the ideal one ("the ideal
  turn around is fast and leave the character back animated for the last 2 seconds"; "turn around for casting needs 6 2 for idle back"):
  the turn in the first 4 s, then 2 s of idle on his back, alive and moving (shoulders, head, weight, robe, grip), never still.
  **THE TURN MOTION IS NEERA'S** (Attachments/NeeraVeo/NeeraTurnAroundV2.mp4; the user, 2026-11-28: "do you even understand the motion ?
  look at Neeras turn around", then "thanks make it the standard moving forward"): "he turns around in one quick, natural turn of about two
  seconds, his whole body turning together as his feet step around, passing through a side profile facing the left side of the frame until
  his back is fully to the camera ... the turn starts at once and is finished well within the first 4 seconds, exactly half a turn, never
  more" — never head-first, never slow or casual, never a spin, no invented reason. The Salazar V2 Turn Around for Casting (2026-11-28) is
  the model prompt; **Turn Around for Depth Mechanics**, 6 s, ONE continuous turn
  that never stops in the middle and ends as the back reaches the camera ("cant stop in the middle"); he tests whether it also serves the
  cast or is too slow. In both, the weapon is "held up off the floor in his hand the whole
  time, its foot never touching the ground": no turning it, no grip change, never banging it on the floor ("he shouldnt be playing with
  the staff when he turns"; "he kept banging the staff on the floor and ruined any sensation that he was casting"). The old "4 s + 2 s
  still on the back" is gone; any other short move 4 s.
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

**(REPLACED by RULES FOR LIFE 13, the WAITING LOOP.)** **An idle is a calm, restrained ACTIVE idle, never standing still** (the user, 2026-11-26: "a menina nem se mexe no idle, isso não é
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

Settings (in the generator, not in the prompt): vertical 9:16, 1080 × 1920 when offered (720 × 1280 otherwise), 24 fps, walks 6 s (the user, 2026-11-20: "a walk is never more than 6"; never write 8 s for a walk), idles 6 s always, 4 s is enough for a hit.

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
