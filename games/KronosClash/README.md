# KRONOS CLASH

Jeu de combat 2D arcade construit entierement sur **WinEngine** (aucune modification faite a `WinEngine/` ni a `WinTools/`).

## Compilation (Windows / MSYS2 UCRT64 + Ninja)

Depuis `C:\Dev\games\KronosClash` :

```powershell
cmake --preset kronos-ucrt64
cmake --build --preset kronos-ucrt64
.\build\bin\KronosClash.exe
```

*(Tu peux aussi compiler en ligne de commande classique :)*

```powershell
cmake --build build --target KronosClash
```

## Combattants

- **VEX** (*Chrono Striker*) — Polyvalent, bons coups normaux, boule d'energie et `SOLAR BREAKER`.
- **KAI** (*Phantom Blade*) — Tres rapide, double air-dash, combos rapides et `TEMPEST SEVER`.
- **ROK** (*Iron Bastion*) — Tank puissant, armure sur coup lourd, guard-crush et `TITAN CRUSH`.
- **NYX** (*Void Oracle*) — Zoneuse longue portee, double orbe d'eclipse et `ECLIPSE CANNON`.

## Arenes

- **TORII DUSK** (temple crepusculaire & lanternes flottantes)
- **AETHER CITADEL** (monolithes flottants & anneau orbital)
- **NEON FORGE** (reacteur central & colonnes plasma)

## Commandes

### Menu de selection
- **P1** : `Q` / `D` (ou `A` / `D`)
- **P2 / CPU** : `Fleche Gauche` / `Fleche Droite`
- **Mode (1J vs CPU / 2J Local)** : `Tab`
- **Arene** : `Z` / `W` / `Fleche Haut`
- **Difficulte CPU** : `S` / `Fleche Bas`
- **Lancer** : `Entree` ou `Espace`

### Combat
- **Joueur 1** (AZERTY et QWERTY supportes + Manette slot 0) :
  - Deplacer : `Q` / `D` (ou `A` / `D`)
  - Sauter : `Z` / `W` / `Espace`
  - Accroupir : `S`
  - Coup leger : `J`
  - Coup lourd : `K` (*Avant + K* = Overhead, *Bas + K* = Balayette)
  - Special : `L` (Projectile — *Haut + L* = Uppercut anti-air invincible)
  - Super Overdrive : `U` (cout : 1 barre de Super)
  - Garde : `O` (ou reculer quand l'adversaire attaque)
- **Joueur 2** (2J Local + Manette slot 1) :
  - Deplacer : `Fleches`
  - Leger : `Pavé num. 1` (ou `N`)
  - Lourd : `Pavé num. 2` (ou `M`)
  - Special : `Pavé num. 3` (ou `,`)
  - Super : `Pavé num. 5` (ou `.`)
  - Garde : `Pavé num. 0` (ou `Shift Droit`)
- **Motions arcade** : `236 + L/K` (onde), `623 + K` (anti-air), `236 + L/U` (Super), `66` / `44` (dash)
- **Pause** : `Echap` ou `P`
- **Afficher les Hitboxes / Hurtboxes / Pushboxes** : `F1`

## Audio & Graphismes

Aucun fichier externe obligatoire : les bruitages sont synthetises en memoire dans `win::AudioManager`, la police est chargee automatiquement depuis `C:/Windows/Fonts/` (ou `assets/font.ttf` si tu en ajoutes une), et les combattants, effets de particules et arenes sont dessines de facon procedurale.
