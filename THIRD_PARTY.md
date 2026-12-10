# Composants tiers

Le paquet de dirt2recomp contient ou intègre les composants suivants. Le texte de chaque licence
est fourni dans le dossier `licences` du paquet.

| Composant | Rôle | Licence | Source |
|---|---|---|---|
| ReXGlue SDK 0.13.1 (fork) | Recompilation et runtime Xbox 360 | BSD 3 clauses (inclut du code de Xenia, BSD) | https://github.com/41437y/rexglue-sdk, branche `upscaling-spatial` (commit `80103d7`, basé sur `0834472` de https://github.com/rexglue/rexglue-sdk) |
| AMD FidelityFX FSR 1 et CAS | Upscaling et netteté à l'affichage (shaders précompilés repris de Xenia) | MIT | https://github.com/GPUOpen-Effects/FidelityFX-FSR, https://github.com/GPUOpen-Effects/FidelityFX-CAS — textes dans `thirdparty/rexglue-sdk/docs/licenses/` |
| NVIDIA DLSS SDK 310.9.16 (facultatif) | DLSS / DLAA (`nvngx_dlss.dll`, `nvsdk_ngx_d.lib`, en-têtes) | Licence NVIDIA RTX SDKs, **jamais dans le dépôt** : téléchargé par `tools/dlss/get-dlss.ps1` après acceptation de la licence ; permission GPL article 7 dans `COPYING.md` | https://github.com/NVIDIA/DLSS — licence copiée à côté de l'exécutable (`nvngx_dlss_LICENSE.txt`) |
| AMD FSR SDK 2.4.0 (facultatif) | Génération d'images FSR (`amd_fidelityfx_loader_dx12.dll`, `amd_fidelityfx_framegeneration_dx12.dll`) | DLL signées sous licence AMD (redistribution binaire permise, pas de désassemblage), **jamais dans le dépôt** : téléchargées par `tools/fidelityfx/get-fidelityfx.ps1` ; en-têtes de l'API sous MIT dans le SDK ReXGlue (`thirdparty/fidelityfx`) ; permission GPL article 7 dans `COPYING.md` | https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK — licence copiée à côté de l'exécutable (`amd_fidelityfx_LICENSE.md`) |
| FFmpeg (libavcodec, libavutil) | Décodage audio XMA / WMA Pro | **LGPL 2.1 ou ultérieure** — liée statiquement dans `rexkernel.dll` | sous-module `thirdparty/FFmpeg` du SDK (commit `0604b46`) |
| libmspack (lzxd) | Décompression LZX | **LGPL 2.1** — liée statiquement | sous-module `thirdparty/libmspack` du SDK (commit `3059077`) |
| SDL3 | Fenêtre, audio, manettes | zlib | sous-module `thirdparty/sdl3` du SDK |
| SDL_GameControllerDB | Correspondances de manettes | zlib | https://github.com/mdqinc/SDL_GameControllerDB |
| Dear ImGui | Menus en surimpression | MIT | sous-module `thirdparty/imgui` du SDK |
| spdlog (avec fmt), toml++, inja | Journaux, texte, configuration | MIT | sous-modules du SDK |
| CLI11, excrypt | Ligne de commande, cryptographie XEX | BSD 3 clauses | sous-modules du SDK |
| Tracy | Profilage | BSD 3 clauses | sous-module `thirdparty/tracy` du SDK |
| xxHash | Hachage | BSD 2 clauses | sous-module `thirdparty/xxHash` du SDK |
| glslang, Vulkan-Headers, VulkanMemoryAllocator, DXC, dxbc, SIMDe, stb, TLSF | Shaders, rendu, utilitaires | Licences permissives (Apache 2.0, MIT, BSD, domaine public) | sous-modules du SDK |
| Runtime Visual C++ | Bibliothèque C++ de Windows | Licence redistribuable Microsoft | Visual Studio 2026 |

## Outils non distribués

Le désassembleur PowerPC `disasm` (issu de binutils, **GPL 2**) n'est utilisé que par l'outil de
recompilation `rexglue`, qui sert à la compilation. Il n'est ni lié aux DLL du jeu ni inclus dans le paquet.

## Bibliothèques LGPL (FFmpeg, libmspack)

Ces bibliothèques sont liées statiquement. Conformément à la LGPL, le code source complet nécessaire
pour reconstruire les DLL concernées avec une version modifiée de ces bibliothèques est disponible :
le dépôt dirt2recomp (avec ses sous-modules) et le SDK ReXGlue, aux commits indiqués ci-dessus, ainsi
que les instructions de compilation du [README](README.md). Les DLL du SDK (`rex*.dll`) peuvent être
reconstruites et remplacées indépendamment du code recompilé du jeu.
