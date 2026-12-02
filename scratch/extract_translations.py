import json
import re

# Read current ui-text.json
with open('content/data/ui-text.json', 'r', encoding='utf-8') as f:
    ui_data = json.load(f)

eng = ui_data.setdefault('english', {})

# Spell dictionary
spells = {}
with open('apps/sandbox/SpellsMenu.h', 'r', encoding='utf-8') as f:
    text = f.read()

pattern = re.compile(r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"')
for match in pattern.finditer(text):
    kind, pt, en = match.groups()
    spells[pt] = en

with open('engine/world/Spells.cpp', 'r', encoding='utf-8') as f:
    s_text = f.read()

if 'kSpellNamesEnglish[]' in s_text:
    block = s_text.split('kSpellNamesEnglish[]')[1].split('};')[0]
    kspell_pat = re.compile(r'\{"([^"]+)",\s*"([^"]+)"\}')
    for kind, en in kspell_pat.findall(block):
        m = re.search(r'\{"' + re.escape(kind) + r'",\s*"([^"]+)"', s_text)
        if m:
            pt = m.group(1)
            spells[pt] = en

print(f"Extracted {len(spells)} spells")
for pt, en in spells.items():
    eng[pt] = en

# Additional game menus, options, and HUD translations
extra_translations = {
    # Main and Options menus
    "Jogo": "Game",
    "Salvar jogo": "Save Game",
    "Carregar jogo": "Load Game",
    "Voltar à tela inicial": "Return to Title Screen",
    "Gráficos": "Graphics",
    "Sombras": "Shadows",
    "Luzes locais": "Local Lights",
    "FX atmosféricos": "Atmospheric FX",
    "Personagens": "Characters",
    "Invocações": "Summons",
    "Inimigos": "Enemies",
    "Texturas 3D": "3D Textures",
    "Luz do grupo à noite": "Party Light at Night",
    "Câmera": "Camera",
    "Original": "Original",
    "Segue quem anda": "Follows Walks",
    "Profundidade": "Depth",
    "Travelling": "Travelling",
    "Giro da câmera em paradas de 30°": "Camera Turn in 30° Stops",
    "Tela cheia": "Fullscreen",
    "Áudio": "Audio",
    "Silenciar": "Mute",
    "Som das cutscenes": "Cutscene Sound",
    "Música": "Music",
    "Efeitos sonoros": "Sound Effects",
    "Volume da cutscene": "Cutscene Volume",
    "Idiomas": "Languages",
    "Interface e nomes": "UI and Names",
    "Diálogos": "Dialogues",
    "Idioma das legendas": "Subtitle Language",
    "Português (Brasil)": "Portuguese (Brazil)",
    "Português": "Portuguese",
    "Acessibilidade": "Accessibility",
    "Exibir legendas": "Show Subtitles",
    "Tamanho do diálogo": "Dialogue Size",
    "Normal": "Normal",
    "Grande": "Large",
    "Muito grande": "Extra Large",
    "Opções": "Options",
    "OPÇÕES": "OPTIONS",
    "Fechar": "Close",
    "Alterações salvas automaticamente.": "Changes saved automatically.",
    "Não foi possível gravar as alterações.": "The changes could not be saved.",
    "Como jogar": "How to Play",
    "Entendi": "Got It",
    "Velocidade": "Speed",
    "Lenta": "Slow",
    "Rápida": "Fast",
    "Efeitos": "Effects",
    "Cutscenes": "Cutscenes",
    "Volumes": "Volumes",
    "Continuar": "Continue",
    "Desistir": "Give Up",
    "Encerrar teste": "End Test",
    "Tela inicial": "Title Screen",
    "Encerrar teste?": "End Test?",
    "Sair da batalha?": "Leave Battle?",
    "Sair": "Leave",
    "O teste da batalha termina aqui.": "The battle test ends here.",
    "A luta fica sem vitória e nada é concluído.": "The fight ends with no victory and nothing is completed.",
    "Alta": "High",
    "Cinemática Média": "Cinematic Medium",
    "Média": "Medium",
    "Leve": "Light",
    "Cinemática Leve": "Cinematic Light",
    "Extra baixa": "Extra Low",
    "Nova campanha": "New Campaign",
    "Modo teste": "Test Mode",
    "Voltar": "Back",
    "MISSÕES": "MISSIONS",

    # Battle Bar & Combat HUD
    "Atacar": "Attack",
    "Atacar · ": "Attack · ",
    "Esperar": "Wait",
    "Cancelar": "Cancel",
    "Missões": "Quests",
    "Abrir log": "Open Log",
    "Fechar o log": "Close Log",
    "Fechar o log e ver o status": "Close log and view status",
    "Abrir o log de combate": "Open combat log",
    "Fim do turno": "End Turn",
    "Mão Secundária": "Off-Hand",
    "Examinar": "Examine",
    "Arrombar": "Pick Lock",
    "Fugir combate": "Flee Battle",
    "Fugir combate · ": "Flee battle · ",
    "Usar waypoint": "Use Waypoint",
    "Encerrar missão": "End Mission",
    "Ordem": "Order",
    "Rodada": "Round",
    "vez de": "turn of",
    "vez de {}": "{}'s turn",
    "Vida": "HP",
    "Vida ": "HP ",
    "PA": "AP",
    "Alc": "Rng",
    "AT": "ATK",
    "MAG": "MAG",
    "DF": "DEF",
    "DEX": "DEX",
    "Nv": "Lv",
    "Nv ": "Lv ",
    "NÍVEL MÁX.": "MAX LEVEL",
    "· NÍVEL MÁX.": "· MAX LEVEL",
    "· NÍVEL MÁX": "· MAX LEVEL",
    "Restam": "Left",
    "restam": "left",
    "Custo:": "Cost:",
    "Custo: ": "Cost: ",
    "Sem cargas": "No uses left",
    "PA insuficiente": "Insufficient AP",
    "Já agiu neste turno": "Already acted this turn",
    "Sem alvos válidos": "No valid targets",
    "Recarga:": "Cooldown:",
    "turno": "turn",
    "turnos": "turns",
    "Mover": "Move",
    "Mover até aqui:": "Move here:",
    "Confirmar": "Confirm",
    "O inimigo age…": "The enemy acts…",
    "Clique num aliado ou num inimigo para ver o status.": "Click an ally or enemy to view status.",
    "Nada aconteceu ainda.": "Nothing happened yet.",
    "Aliado": "Ally",
    "Aliada": "Ally",
    "Inimigo": "Enemy",
    "Inimiga": "Enemy",
    "Previsão de ataque": "Attack forecast",
    "Contra-ataque": "Counter",
    "Sem contra-ataque": "No counter",
    "dano": "dmg",
    " · Fatal": " · Fatal",
    "Efeitos ativos:": "Active effects:",

    # Terrain
    "Terreno": "Terrain",
    "Planície": "Plains",
    "Água": "Water",
    "Água Profunda": "Deep Water",
    "Floresta": "Forest",
    "Rocha": "Rock",
    "Pântano": "Swamp",
    "Estrada": "Road",
    "Ponte": "Bridge",
    "Barricada": "Barricade",
    "Abismo": "Void",
    "Chamas": "Flames",
    "Brasas": "Embers",
    "Intransponível": "Impassable",
    "Custo de movimento": "Move cost",
    "Cobertura": "Cover",
    "Dano de terreno": "Hazard damage",

    # Classes
    "Guerreiro": "Warrior",
    "Guerreira": "Warrior",
    "Patrulheiro": "Ranger",
    "Patrulheira": "Ranger",
    "Arqueiro": "Archer",
    "Arqueira": "Archer",
    "Mago": "Mage",
    "Maga": "Mage",
    "Mago Negro": "Black Mage",
    "Curandeiro": "Healer",
    "Curandeira": "Healer",
    "Lanceiro": "Lancer",
    "Vanguarda": "Vanguard",
    "Mestre da Espada": "Swordmaster",
    "Arauto da Guerra": "Warbringer",
    "Guardião da Lua": "Moonwarden",
    "Conjurador": "Conjurer",
    "Conjuradora": "Conjurer",
    "Arcanista": "Arcanist",
    "Necromante": "Necromancer",
    "Bruxo": "Warlock",
    "Bruxa": "Witch",
    "Elementalista": "Elementalist",
    "Cruzado": "Crusader",
    "Paladino": "Paladin",
    "Clérigo": "Cleric",
    "Bispo": "Bishop",
    "Sentinela": "Sentinel",
    "Templário": "Templar",
    "Espadachim": "Swordsman",

    # Potions & Items
    "Poção Fraca": "Minor Healing Potion",
    "Poção Média": "Medium Healing Potion",
    "Poção De Cura Potente": "Potent Healing Potion",
    "Poção De Curar Doenças": "Cure Disease Potion",
    "Poção De Mana Pequena": "Small Mana Potion",
    "Poção De Mana Média": "Medium Mana Potion",
    "Poção De Mana Grande": "Large Mana Potion",
    "Poção de Cura": "Healing Potion",
    "Gazua": "Lockpick",
    "Mochila": "Backpack",
    "Mão Principal": "Main Hand",
    "Jogar Fora": "Discard",

    # Panels
    "Escolhas": "Choices",
    "Magias": "Spells",
    "Heróis": "Heroes",
    "Para": "For",
    "Organizar:": "Organize:",
    "Por Tier": "By Tier",
    "Por Tipo / Escola": "By Type / School",
    "Buscar (ex: fogo, cura, cleave, t3)...": "Search (e.g. fire, heal, cleave, t3)...",
    "Limpar": "Clear",
    "Resultados da Busca": "Search Results",
    "Nenhuma magia ou habilidade encontrada.": "No spell or skill found.",
    "Truques & Especiais (Tier 0)": "Cantrips & Specials (Tier 0)",
    "Itens": "Items",
    "Efeitos elementais": "Elemental Effects",
    "Efeitos soltos": "Loose Effects",
    "Visualizar": "Preview",
    "Testar": "Test",
    "sem efeito ainda": "no effect yet",
    "Fogo": "Fire",
    "Gelo": "Ice",
    "Raio": "Lightning",
    "Raio / Eletricidade": "Lightning / Electricity",
    "Arcano": "Arcane",
    "Sagrado": "Holy",
    "Sagrado & Cura": "Holy & Healing",
    "Trevas": "Darkness",
    "Trevas & Necromancia": "Darkness & Necromancy",
    "Veneno": "Poison",
    "Veneno & Ácido": "Poison & Acid",
    "Marcial": "Martial",
    "Habilidades Marciais / Armas": "Martial Skills / Weapons",

    # Creatures / Monsters
    "Mosquito Vampiro": "Vampire Mosquito",
    "Telesm": "Telesm",
    "Telesm (Inimigo)": "Telesm (Enemy)",
    "Boi Morto-vivo": "Undead Ox",
    "Boi Zumbi": "Zombie Ox",
    "Zumbi": "Zombie",
    "Esqueleto": "Skeleton",
    "Bruxa de Fogo": "Fire Witch",
    "Troll da caverna": "Cave Troll",
    "Cão de guerra": "War Dog",
    "Cão Zumbi": "Zombie Dog",
    "Cervo Azul do Pântano": "Swamp Blue Deer",
    "Aparição": "Wraith",
    "Espectro em Brasa": "Ember Wraith",
    "Slime": "Slime",
    "Lodo Corrosivo": "Corrosive Slime",
    "Lobo": "Wolf",
    "Urso": "Bear",
    "Aranha Gigante": "Giant Spider",
    "Sahagin": "Sahagin",
}

for k, v in extra_translations.items():
    eng[k] = v

print(f"Total english translations: {len(eng)}")

with open('content/data/ui-text.json', 'w', encoding='utf-8') as f:
    json.dump(ui_data, f, ensure_ascii=False, indent=2)

print("Saved content/data/ui-text.json successfully")
