# UkeIt — Acoustic Ukulele & Tropical Synth Studio (VST3 / AU + C++17 JUCE Engine)

Interactive browser-based studio prototype and real-time-safe **C++17 / JUCE Cook Islands (*Kūki ‘Āirani* / *‘ukarere*) Strumming Engine**.

## Included Modules
- `index.html`: Warm Tamanu & Koa Studio web app (`Koa`, `Sunlit`, `Rack` themes), 4-string & 8-string Tamanu ukulele, differentiated Downstroke/Upstroke physics, 16-step manual groove & 4-bar chord programmer, Kygo/Matoma/DJ Snake synth layers, and Batch Sample Auto-Tuner.
- `Source/StrumEngine/UkeItCookIslandsStrummer.h` & `.cpp`: Zero-allocation real-time-safe C++17 JUCE strumming engine + `MonofilamentSnapShaper`.
- `Source/StrumEngine/ProcessorWiringExample.cpp`: Minimal `UkeItAudioProcessor` APVTS & `processBlock()` integration snippet.

## Deploy to GitHub Pages
1. Push the contents of this repository to GitHub (`main` branch).
2. In your GitHub repository, open **Settings -> Pages** and select **GitHub Actions** as the source.
3. Your live interactive studio mockup will be hosted at `https://<your-username>.github.io/<repo-name>/`.
