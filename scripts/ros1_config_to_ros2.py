#!/usr/bin/env python3
"""Convert the frozen effective ROS1 YAML, without changing physical parameter values."""
import argparse
import sys
import yaml
TYPES = {
  "time_offset": "double",
  "publish.path_en": "bool",
  "publish.scan_publish_en": "bool",
  "publish.dense_publish_en": "bool",
  "publish.scan_bodyframe_pub_en": "bool",
  "common.lid_topic": "string",
  "common.imu_topic": "string",
  "common.time_sync_en": "bool",
  "mapping.map_range": "float",
  "mapping.max_iteration": "int",
  "mapping.max_points_size": "int",
  "mapping.max_mature_points_size": "int",
  "mapping.layer_point_size": "vector<double>",
  "mapping.max_layer": "int",
  "mapping.voxel_size": "double",
  "mapping.down_sample_size": "double",
  "mapping.plannar_threshold": "double",
  "mapping.sigma_num": "double",
  "mapping.extrinsic_est_en": "bool",
  "mapping.extrinsic_T": "vector<double>",
  "mapping.extrinsic_R": "vector<double>",
  "localizability.en_network": "bool",
  "localizability.degeneracy_detection_mode": "int",
  "localizability.remove_g": "bool",
  "localizability.remove_bias": "bool",
  "localizability.rotation_invariant": "bool",
  "localizability.buffer_len": "int",
  "localizability.publish_estimated_value": "bool",
  "localizability.optimize_degeneracy_only": "bool",
  "localizability.update_mode": "int",
  "localizability.model_name": "string",
  "localizability.use_gpu": "bool",
  "localizability.num_threads": "int",
  "localizability.en_constrained_optimize": "bool",
  "localizability.update_rotation_via_velocity": "bool",
  "localizability.t_th": "double",
  "localizability.acc_unit": "int",
  "localizability.net_vel_scale": "double",
  "localizability.en_degeneracy_weight": "bool",
  "noise_model.ranging_cov": "double",
  "noise_model.angle_cov": "double",
  "noise_model.gyr_cov": "double",
  "noise_model.acc_cov": "double",
  "noise_model.b_gyr_cov": "double",
  "noise_model.b_acc_cov": "double",
  "publish.pub_voxel_map": "bool",
  "publish.publish_max_voxel_layer": "int",
  "publish.scan_semantic_publish_en": "bool",
  "publish.publish_state_value": "bool",
  "publish.console_status_en": "bool",
  "preprocess.blind_min": "double",
  "preprocess.blind_max": "double",
  "preprocess.lidar_type": "int",
  "preprocess.scan_line": "int",
  "preprocess.scan_rate": "int",
  "preprocess.point_filter_num": "int",
  "preprocess.feature_extract_enable": "bool",
  "localizability.model_dir": "string"
}

def flatten(data, prefix=""):
    if not isinstance(data, dict):
        raise ValueError("parameter YAML must be a mapping")
    out = {}
    for k, v in data.items():
        key = (prefix + "." + str(k) if prefix else str(k)).replace("/", ".")
        if isinstance(v, dict):
            items = flatten(v, key)
        else:
            items = {key: v}
        for name, value in items.items():
            if name in out:
                raise ValueError("duplicate parameter " + name)
            out[name] = value
    return out

def coerce(v, t):
    if t == "bool":
        if isinstance(v, bool): return v
        if type(v) is int and v in (0,1): return bool(v)
    elif t in ("int", "double", "float"):
        if type(v) in (float,int):
            if t == "int":
                if int(v) == v: return int(v)
            else: return float(v)
    elif t == "vector<double>":
        if isinstance(v,list) and all(type(x) in (float,int) for x in v): return [float(x) for x in v]
    elif t in ("string", "std::string") and isinstance(v,str): return v
    raise ValueError(f"invalid value {v!r} for {t}")

def main():
    p=argparse.ArgumentParser()
    p.add_argument("input")
    p.add_argument("output")
    p.add_argument("--allow-unused",action="store_true")
    a=p.parse_args()
    with open(a.input) as f: raw=yaml.safe_load(f)
    if "/**" in raw and "ros__parameters" in raw["/**"]:
        raw=raw["/**"]["ros__parameters"]
    result={}
    for k,v in flatten(raw).items():
        if k not in TYPES:
            if not a.allow_unused: raise ValueError("unused/unknown parameter: "+k)
            print("unused: "+k,file=sys.stderr)
            continue
        result[k]=coerce(v,TYPES[k])
    for k,n in (("mapping.extrinsic_T",3),("mapping.extrinsic_R",9)):
        if len(result.get(k,[]))!=n: raise ValueError("missing/invalid "+k)
    with open(a.output,"w") as f: yaml.safe_dump({"/**":{"ros__parameters":result}},f,sort_keys=False)

if __name__=="__main__": main()
