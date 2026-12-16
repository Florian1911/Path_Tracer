# Accélérateur Matériel de Path Tracing sur SoC Zynq-7000 (PYNQ-Z2)

Implémentation d'un moteur de rendu par lancer de rayons (*Path Tracer*) accéléré sur la logique programmable (PL) d'un SoC **AMD Xilinx Zynq-7000** (carte **PYNQ-Z2**), conçu en C++ via **Vitis HLS** et intégré sous **Vivado**.

> **Auteurs :** Florian Lefebvre & Maxime Louviau

[![Démonstration vidéo sur PYNQ-Z2](https://img.youtube.com/vi/ytmMY4pNVUI/maxresdefault.jpg)](https://www.youtube.com/watch?v=ytmMY4pNVUI)

> **Vidéo de démonstration :** [Voir la vidéo sur YouTube](https://www.youtube.com/watch?v=ytmMY4pNVUI)

---

## Architecture du Système

Le projet repose sur une architecture hétérogène combinant le système processeur ARM Cortex-A9 (**PS**) et le circuit FPGA (**PL**) :

* **Processing System (PS) :** Exécute l'environnement JupyterLab sous Python (`PYNQ`), alloue le tampon mémoire contigu en DDR3, configure les registres de l'accélérateur via **AXI4-Lite** et récupère l'image finale.
* **Programmable Logic (PL) :**
  * **IP `compute` (Vitis HLS) :** Calcule les intersections rayon-sphère, les rebonds diffus aléatoires (PRNG *Xorshift*) et la correction gamma, puis émet les pixels RGB sur un bus **AXI4-Stream**.
  * **AXI DMA :** Transfère le flux de pixels à haute vitesse vers la mémoire DDR3 via le port haute performance **S_AXI_HP0** (mode écriture seule `S2MM`, sans *Scatter-Gather*).

### Optimisations Matérielles (Pragmas HLS)
Afin d'adapter l'algorithme en virgule flottante aux contraintes de ressources du composant `xc7z020clg400-1` (220 blocs DSP) :
* **Limitation d'allocation (`ALLOCATION`) :** Contrôle strict du nombre d'opérateurs flottants instanciés (8 `fmul`, 8 `fadd`, 2 `fdiv`, 2 `sqrtf`) pour éviter la saturation logique.
* **Pipelining (`PIPELINE II=2`) :** Chevauchement des calculs d'intersection sur les 4 sphères de la scène pour réduire la latence de traversée.
* **Contrôle de hiérarchie (`INLINE off` / `UNROLL off`) :** Réutilisation des sous-blocs matériels (`hit_sphere`, `random_in_hemisphere`) pour minimiser l'empreinte sur le FPGA.

---

## Contenu du Dépôt

| Fichier | Description |
| :--- | :--- |
| `raytracer.h` | Définitions des types, structures et prototypes pour la synthèse HLS. |
| `raytracer.cpp` | Noyau C++ synthétisable du *Path Tracer* (fonction top-level `compute`). |
| `tb_raytracer.cpp` | Banc de test (*Testbench*) C++ pour la validation fonctionnelle avant synthèse. |
| `pathtracerHard.ipynb` | Notebook Jupyter de pilotage matériel et d'affichage sur la carte PYNQ-Z2. |

---

## Prérequis

* **Logiciels :** AMD Vivado Design Suite & Vitis Unified IDE (`2023.2`)
* **Matériel :** Carte **PYNQ-Z2** (`xc7z020clg400-1`) connectée au réseau local

---

## Guide de Déploiement Rapide

### 1. Synthèse de l'IP (Vitis HLS)
1. Créer un composant HLS ciblant le composant **`xc7z020clg400-1`** avec une horloge de **`10 ns`** ($100\text{ MHz}$).
2. Ajouter `raytracer.cpp` et `raytracer.h` dans les sources de synthèse, et définir **`compute`** comme fonction *Top*.
3. Ajouter `tb_raytracer.cpp` dans les sources de *Testbench*.
4. Exécuter successivement **C Simulation**, **C Synthesis** puis **Package** (exportation au format Vivado IP).

### 2. Intégration Système (Vivado)
1. Créer un projet RTL ciblant la carte **`pynq-z2`** et ajouter le répertoire `hls/impl/ip` dans *Settings > IP > Repository*.
2. Créer un *Block Design* et ajouter le **ZYNQ7 Processing System** (exécuter *Run Block Automation*).
3. Dans la configuration du Zynq :
   * Activer l'interface esclave **`S AXI HP0`** (*PS-PL Configuration*).
   * Vérifier que **`FCLK_CLK0`** est réglée à **`100 MHz`** (*Clock Configuration*).
4. Ajouter l'IP **`compute`** et un bloc **`AXI Direct Memory Access`** (décocher *Scatter Gather Engine* et *Read Channel*).
5. Relier manuellement **`out_stream`** (`compute`) à **`S_AXIS_S2MM`** (`axi_dma`), puis lancer **Run Connection Automation** (*All Automation*).
6. Valider le design (**F6**), générer le **HDL Wrapper**, puis lancer **Generate Bitstream**.

### 3. Exécution sur la Carte PYNQ-Z2
1. Récupérer les fichiers générés par Vivado :
   * `design_1_wrapper.bit` (dans `.runs/impl_1/`)
   * `design_1.hwh` (dans `.gen/sources_1/bd/design_1/hw_handoff/`)
2. Téléverser ces deux fichiers ainsi que `pathtracerHard.ipynb` sur l'interface JupyterLab de la PYNQ-Z2.
3. Renommer impérativement les fichiers matériels avec le même préfixe :
   * `design_1_wrapper.bit` $\rightarrow$ **`raytracer.bit`**
   * `design_1.hwh` $\rightarrow$ **`raytracer.hwh`**
4. Ouvrir et exécuter **`pathtracerHard.ipynb`** pour lancer le rendu matériel (ex. résolution $80 \times 60$, 8 échantillons/pixel en ~0,16 s). Aperçu disponible en vidéo : [https://www.youtube.com/watch?v=ytmMY4pNVUI](https://www.youtube.com/watch?v=ytmMY4pNVUI).

---

## Cartographie des Registres AXI4-Lite (`compute`)

| Offset | Registre | Description |
| :--- | :--- | :--- |
| `0x00` | `CTRL` | Contrôle d'exécution (`ap_start`, `ap_done`, `ap_idle`, `ap_ready`) |
| `0x18` | `width` | Largeur de l'image en pixels |
| `0x20` | `height` | Hauteur de l'image en pixels |
| `0x28` | `samples_per_pixel` | Nombre de rayons lancés par pixel (anti-aliasing / bruit) |
