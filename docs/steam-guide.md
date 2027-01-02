# How to Find, Buy, and Download the Right Skyrim Version on Steam

OpenSK requires the **original 2011 PC release of Skyrim** (including **Legendary Edition**). Because Bethesda hid the 2011 version from Steam's search bar after releasing Special Edition, it is easy to buy or copy the wrong one.

| Version | Steam AppID | Works? |
|---|---|---|
| **The Elder Scrolls V: Skyrim (2011)** | `72850` | **Yes** |
| **The Elder Scrolls V: Skyrim — Legendary Edition (2013)** | `72850` | **Yes** *(same base game; DLCs are ignored automatically)* |
| **Skyrim Special Edition (2016)** | `489830` | **No** |
| **Skyrim Anniversary Edition (2021)** | `489830` | **No** |

---

## Step 1: Open the hidden Steam page for Skyrim (2011)

The 2011 edition will **not** show up when you search "Skyrim" in Steam — you must open it using its direct Steam URL:

👉 **[https://store.steampowered.com/app/72850/The_Elder_Scrolls_V_Skyrim/](https://store.steampowered.com/app/72850/The_Elder_Scrolls_V_Skyrim/)**

*(Or paste `steam://store/72850` into your browser / Windows Run dialog to open it straight inside the Steam desktop app.)*

Check that you're on the right page before buying:
1. Title says **`The Elder Scrolls V: Skyrim`** (no "Special Edition").
2. Release date says **`10 Nov, 2011`**.
3. Yellow notice says it is **unlisted on the Steam store**.
4. Click **Add to Cart**, buy it (or click **Play / Install** if you already own Skyrim 2011 or Legendary Edition), and install it on your PC (~6 GB).

![Steam store page for Skyrim 2011 (AppID 72850)](images/01-steam-store-2011.png)

---

## Step 2: Open your Skyrim folder in Steam

Once the download finishes in Steam:
1. Find **`The Elder Scrolls V: Skyrim`** in your Steam Library (**not** *Special Edition*) and **right-click** it.
2. Hover over **Manage**.
3. Click **Browse local files**.

![Steam Library right-click Manage Browse local files](images/02-steam-browse-files.png)

*(Default Windows path: `C:\Program Files (x86)\Steam\steamapps\common\Skyrim`)*

---

## Step 3: Verify the `Data` folder and copy it to your handheld

Open the **`Data`** folder inside `Skyrim` and make sure the `.bsa` files do **not** have numbers at the end:
- **Right version (2011 / Legendary Edition):** `Skyrim - Meshes.bsa`, `Skyrim - Textures.bsa`, `Skyrim - Voices.bsa`
- **Wrong version (Special / Anniversary Edition):** `Skyrim - Meshes0.bsa`, `Skyrim - Textures0.bsa`...

Then copy that **`Data`** folder into the `opensk/` folder on your handheld's SD card (right next to `COPY YOUR SKYRIM FILES INTO THIS FOLDER.txt`). The `Video/` subfolder holds only the logo film shown before the title; DLCs (`Dawnguard`, `HearthFires`, `Dragonborn`) are automatically ignored.

![Verify Skyrim 2011 Data folder vs Special Edition and copy to opensk](images/03-verify-and-copy-data.png)

Plug your handheld into a charger, launch **Skyrim** from your Ports menu, and wait ~17 minutes (on an RG34XX SP) for the one-time on-device conversion to finish!

---

[← Back to README](../README.md)
