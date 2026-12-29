# Video (WinEngine)

Decodage FFmpeg (mp4, mkv, webm, mov, avi, mpg...), son par `AudioManager`, chargement par `ResourceManager`.

    pacman -S mingw-w64-ucrt-x86_64-ffmpeg

A l'execution, les DLL FFmpeg de `C:\msys64\ucrt64\bin` doivent etre dans le PATH ou a cote de l'exe.

## Utilisation

```cpp
win::AudioManager audio;                  // declare en premier : detruit en dernier
audio.initialize();
win::Video::VideoManager videos(audio);
win::ResourceManager resources;
resources.setAudioManager(&audio);
resources.setVideoManager(&videos);

resources.loadVideo("intro", "assets/video/intro.mp4");
videos.playCutscene("intro");

// boucle
if (videos.handleEvent(event)) continue;
videos.update(dt);
videos.drawCutscene(window);
```

- Volume : `VideoOptions::category` choisit le groupe de l'AudioManager (SFX par defaut).
  Pour le changer, charger avec `videos.load(id, path, options)`.
- `audio.pauseAll()` met aussi la video en pause ; `stopAll()` / `stopCategory()` coupent son son.
- Manifeste ResourceManager : section `"videos": [{"name": "intro", "path": "..."}]`.
- Charger les videos sur le thread principal (pas de `loadAllPending(true)`).
- Le decodage est fait sur le thread principal (FFmpeg utilise ses propres threads de calcul).

## Transitions video (`Effects::Transition`)

```cpp
transition.setAudioManager(audio);
transition.setVideoManager(videos);
resources.loadVideo("encre", "assets/transitions/encre.webm");

win::Effects::VideoTransition t;
t.video = "encre";
t.cutTime = 0.6f;         // la scene change a ce moment (< 0 : milieu du clip)
t.videoSound = false;     // coupe le son du clip
t.sound = "whoosh";       // son AudioManager en plus (facultatif)
transition.playVideo(t, [&] { /* changer de scene */ });

// boucle : transition.update(dt); ... dessiner la scene ... transition.render(window);
```

Transparence : WebM VP9 avec alpha (lu par libvpx) ou MOV ProRes 4444. Pas de MP4 H.264.

    ffmpeg -framerate 30 -i image_%04d.png -c:v libvpx-vp9 -pix_fmt yuva420p -auto-alt-ref 0 encre.webm
    ffmpeg -framerate 30 -i image_%04d.png -c:v prores_ks -profile:v 4444 -pix_fmt yuva444p10le encre.mov
