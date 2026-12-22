"""UE editor only. Make three NEW Manny sequences. Existing assets and library rows stay untouched."""
import csv
import re
from pathlib import Path
import unreal as ue

SPELL = "ArcBolt"
VERSION = "Study01"
DRY_RUN = False

ROOT = "/Game/Characters/Mannequins/Anims/Combat/Rokoko"
SOURCE = Path(ue.Paths.project_dir()) / "ArtSource/Animation/Rokoko/Cuts.csv"
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()

def load(path):
    asset = assets.load_asset(path)
    if not asset:
        raise RuntimeError(path)
    return asset

def smooth(t):
    t = max(0.0, min(1.0, t))
    return t*t*(3-2*t)

def interpolate(a, b, t):
    q = [a.x, a.y, a.z, a.w]
    r = [b.x, b.y, b.z, b.w]
    sign = -1 if sum(x*y for x, y in zip(q,r)) < 0 else 1
    result = [(1-t)*x + t*y*sign for x, y in zip(q,r)]
    size = sum(x*x for x in result)**.5
    return ue.Quat(*(x/size for x in result))

def recut(spell, version, dry_run):
    if not re.fullmatch('[A-Za-z0-9_]+', version):
        raise ValueError("Use a version such as Study02")
    with SOURCE.open(encoding="utf-8-sig") as f:
        row = next(r for r in csv.DictReader(f) if r["Spell"] == spell)
    take = load(ROOT+"/Takes/AS_RK_Take_"+row["Take"])
    idle = load("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
    opt = ue.AnimPoseEvaluationOptions()
    local = ue.AnimPoseSpaces.LOCAL
    base = idle.get_anim_pose_at_frame(0,opt)
    start, hit, follow, end = [int(row[x]) for x in ("Start","Contact","Follow","Settle")]
    last = round(take.get_play_length()*30)
    if not (3 <= start < hit < follow < end and round((end-3)*1.25) <= last):
        raise ValueError("Check the four 24fps source frame numbers in Cuts.csv")
    path = ROOT+"/Edits/"+spell
    labels = ("Anticipation","Release","Recovery")
    names = ["AS_RK_"+spell+"_"+version+"_"+label for label in labels]
    if any(assets.does_asset_exist(path+"/"+n) for n in names):
        raise RuntimeError("Version exists. Choose a new VERSION.")
    samples = {}
    def pose(i):
        if i not in samples:
            samples[i] = take.get_anim_pose_at_frame(i,opt)
        return samples[i]
    for label,name,count in zip(labels,names,(21,12,18)):
        keys = []
        for i in range(count+1):
            t = i/count
            if label=="Anticipation":
                peak = .82 if hit-start <= 17 else .92
                frame = start + (hit-start)*min(1,max(0,(t-.06)/(peak-.06)))
                weight = smooth(t/.39)
            elif label=="Release":
                frame,weight = hit+(follow-hit)*t,1.
            else:
                frame,weight = follow+(end-follow)*t,1-smooth((t-.08)/.92)
            f = min(last,(frame-3)*1.25)
            keys.append((pose(int(f)),pose(min(last,int(f)+1)),f-int(f),weight))
        if dry_run:
            continue
        template = load(ROOT+"/"+spell+"/AS_RK_"+spell+"_"+label)
        clip = tools.duplicate_asset(name,path,template)
        if not clip:
            raise RuntimeError(name)
        ctl = clip.controller
        ctl.open_bracket("Retime captured gesture",False)
        try:
            for bone in base.get_bone_names():
                if str(bone).startswith("VB "):
                    continue
                neutral = base.get_bone_pose(bone,local)
                rotations = []
                for a,b,frac,w in keys:
                    q = interpolate(a.get_bone_pose(bone,local).rotation,b.get_bone_pose(bone,local).rotation,frac)
                    rotations.append(interpolate(neutral.rotation,q,w))
                if not ctl.set_bone_track_keys(str(bone),[neutral.translation]*len(keys),rotations,[neutral.scale3d]*len(keys),False):
                    raise RuntimeError(str(bone))
        finally:
            ctl.close_bracket(False)
        if not assets.save_loaded_asset(clip,only_if_is_dirty=False):
            raise RuntimeError(name)
    ue.log("Recut checked "+spell if dry_run else "Recut saved to "+path+" — assign the three clips manually.")

recut(SPELL,VERSION,DRY_RUN)
