"""Create a clothed MakeHuman character and export as GLB using MakeHuman's Python API.

Usage:
  C:\Program Files\makehuman-community\Python\python.exe mh_export_glb.py
"""

import sys
import os

# Add MakeHuman core paths
MH_HOME = r"C:\Program Files\makehuman-community\makehuman"
sys.path.insert(0, os.path.join(MH_HOME, "core"))
sys.path.insert(0, os.path.join(MH_HOME, "apps"))
sys.path.insert(0, os.path.join(MH_HOME, "lib"))
sys.path.insert(0, os.path.join(MH_HOME, "shared"))

import mhmain
import log
from getpath import getSysDataPath, pathToUnicode
from core import G

log.debug("Starting MakeHuman headless export...")

# Initialize MakeHuman
mhm = mhmain.MHMain(disableUi=True)
mhm.setPresetWeight(0)

# Create a new human
human = mhm.human

# Set gender (0.0=female, 1.0=male)
human.setGender(1.0)
human.setAge(25.0)
human.setMuscle(0.4)
human.setWeight(0.3)
human.setHeight(0.5)

# Set proportions
human.setProportion(0.5)

# Apply macro targets
human.applyAllTargets()

# Load hair proxy
from proxy import ProxyManager
proxy_mgr = ProxyManager()

hair_proxy = proxy_mgr.getProxy("bob02", "hair")
if hair_proxy:
    log.debug(f"Loading hair: bob02")
    human.addProxy(hair_proxy)
else:
    log.debug("Hair bob02 not found, skipping")

# Load clothing proxy  
clothes_proxy = proxy_mgr.getProxy("male_casualsuit02", "clothes")
if clothes_proxy:
    log.debug(f"Loading clothes: male_casualsuit02")
    human.addProxy(clothes_proxy)
else:
    log.debug("Clothes male_casualsuit02 not found, skipping")

# Apply the proxies
human.applyProxyMesh()

# Load the game engine skeleton
from skeleton import SkeletonManager
skel_mgr = SkeletonManager()
human.setSkeleton(skel_mgr.getSkeleton("game_engine"))

# Export as GLB
export_path = r"C:\Users\ionco\character\clothed_male.glb"
export_dir = os.path.dirname(export_path)
os.makedirs(export_dir, exist_ok=True)

human.exportGlTF(export_path, embedTextures=True)
log.debug(f"Exported to: {export_path}")
print(f"DONE: {export_path}")
