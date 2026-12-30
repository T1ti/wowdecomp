"""Writes wmo_versions.txt: which version of the tool cut a WMO of the 3.3.5 client (docs/MakePathing.md "Versions"), a line per WMO, for
MakePathing's -a. WMOs of the newest one, 3.3.5, are not listed. Two sources:

- its age (release_wmos.txt, wmo_ages.txt), and for those of 3.0 MOHD flag 4, as pm4gen.MODEL_BUILD;
- MEASURED: WMOs whose floors in the recorded files have the corners of another version than their age says (docs/PM4.md, "A model's own cut",
  "given-build", "tauren-inn"). Nothing in the client marks them, so others like them can be wrong here.

python -I wmo_versions.py        (needs WOW_CLIENT_ROOT)"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import models
import pm4gen

VERSIONS = {'53': '2.0', 'sse': '2.4', 'expression': '3.0', '24': '3.3.5'}      # pm4gen._BUILDS
MEASURED = {
    '1.0': ('HuRuinedBuildingsBig01', 'HuRuinedBuildingsBig02', 'HuRuinedBuildingsBig03'),
    '2.4': ('Undead_SkullTower01', 'RuinedHumanGuardTower01'),
    '3.0a': ('WinterTauren_Inn', 'WinterTauren_GuardTower'),
    '3.0': ('ND_Vrykul_Tower_01', 'ND_Vrykul_Tower_02', 'ND_Vrykul_Dwelling_01', 'ND_Human_TownHall', 'ND_WinterOrc_Barracks', 'ND_WinterTauren_GuardTower',
            'ND_IronDwarf_LargeBuilding', 'ND_Nerubian_Temple06', 'ND_Forsaken_ShipWreck_chunk02', 'redridge_barracks', 'RedRidge_TownHall',
            'BlackrockOrcGreatHall', 'SlaughterHouse', 'Shipwreck_A', 'Pirateship_plank', 'ND_WinterTauren_SmokeHut'),
    '3.3.5': ('ND_Vrykul_cliffhang02',),
}


def main():
    builds = {id(build): VERSIONS[name] for name, build in pm4gen._BUILDS.items()}
    measured = {name.lower(): version for version, names in MEASURED.items() for name in names}
    found, lines = set(), []
    for folder, _, files in os.walk(os.path.join(models.ROOT, 'World')):
        for file in files:
            if not file.lower().endswith('.wmo') or re.search(r'_\d{3}\.wmo$', file.lower()):
                continue
            name = os.path.relpath(os.path.join(folder, file), models.ROOT).replace('/', '\\').lower()
            base = file[:-4].lower()
            if base in measured:
                assert base not in found, name
                found.add(base)
                version = measured[base]
            else:
                version = '1.0' if models.release_wmo(name) else builds[id(pm4gen._model_build(name))]
            if version != '3.3.5':
                lines.append((name, version))
    assert found == set(measured), set(measured) - found
    with open(os.path.join(HERE, 'wmo_versions.txt'), 'w', newline='\n') as f:
        f.writelines('%s %s\n' % (version, name) for name, version in sorted(lines))
    print({v: sum(version == v for _, version in lines) for v in ('1.0', '2.0', '2.4', '3.0a', '3.0')})


if __name__ == '__main__':
    main()
