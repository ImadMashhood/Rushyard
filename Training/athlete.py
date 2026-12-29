"""MuJoCo rollout bank and the two NVIDIA-backed policies used in the steering lab."""

from pathlib import Path
from physics import Bank as Bank, FIELD
import os, hashlib
import numpy as np
import torch
from tensordict import TensorDict
import yaml
from protomotions.agents.common.config import PretrainedModelConfig
from protomotions.agents.common.pretrained import load_pretrained_model_module
from protomotions.agents.peft.prior_with_peft import DiscretePriorWithPEFT
from protomotions.envs.obs.humanoid import (
    compute_humanoid_max_coords_observations as sense,
)
from protomotions.envs.obs.target_poses import build_max_coords_target_poses as targets
from protomotions.utils.rotations import calc_heading

REPO = Path(os.environ.get("PROTO_ROOT", Path.home() / ".cache/rushyard-athlete/proto"))
PRIOR = (
    REPO / "data/pretrained_models/gpc_prior/anatomic_soma_bones/inference_last.ckpt"
)
SHA = "c99ea64c95d517a8e55e14526163f5523c2ef1d3412e45bbf0129778167759ba"
BONES = [
    0,
    3,
    6,
    9,
    12,
    13,
    16,
    19,
    22,
    23,
    26,
    29,
    32,
    33,
    36,
    39,
    40,
    43,
    44,
    47,
    48,
    51,
    52,
]
DEVICE = "cuda"


def tensor(x):
    return torch.as_tensor(x, device=DEVICE, dtype=torch.float32)


def model():
    with PRIOR.open("rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != SHA:
            raise ValueError(
                "Anatomical GPC weights missing or changed. Run Training/setup.sh."
            )
    obj = load_pretrained_model_module(
        PretrainedModelConfig(checkpoint_path=str(PRIOR)), torch.device("cpu")
    )
    return obj.to(DEVICE).eval()


def observe(raw, cmd):
    x, r, v, w = map(tensor, raw)
    obs = sense(x, r, v, w, x.new_zeros(len(x)), anchor_body_index=9)
    heading = calc_heading(r[:, 9], True)
    direction, speed = tensor(cmd).unbind(1)
    a = direction - heading
    goal = torch.stack(
        [
            torch.cos(a) * speed / 2.75,
            torch.sin(a) * speed / 2.75,
            (speed / 2.75 - 0.5) * 2,
        ],
        dim=1,
    )
    return obs, goal


class Policy:
    def __init__(self, net):
        self.net = net
        meta = yaml.safe_load((FIELD / "unified_pipeline.yaml").read_text())
        assert meta["robot"]["anchor_body_index"] == 9 and net.deployable_in_keys == [
            "max_coords_obs"
        ]
        self.scale = tensor(meta["control"]["action_scale"])
        self.offset = tensor(meta["control"]["pd_action_offset"])

    def decode(self, obs, codes):
        td = TensorDict({"max_coords_obs": obs}, batch_size=[len(obs)], device=DEVICE)
        return self.offset + self.net.latent_decoder.decode(td, codes) * self.scale

    def codes(self, tokens):
        return self.net.latent_decoder.indices_to_codes(
            self.net.latent_tokenization.prior_tokens_to_fsq_indices(tokens)
        )

    @torch.no_grad()
    def teacher(self, obs, raw, ref):
        target = targets(*map(tensor, raw), *map(tensor, ref), anchor_body_index=9)
        td = TensorDict(
            {"max_coords_obs": obs, "mimic_target_poses": target},
            batch_size=[len(obs)],
            device=DEVICE,
        )
        enc = self.net.target_latent_encoder
        tokens = enc(td)[enc.target_key]
        z = self.codes(tokens)
        return tokens, z, self.decode(obs, z)

    def init_adapter(self, obs, goal):
        self.adapter = DiscretePriorWithPEFT(
            self.net.prior, rank=8, alpha=16, peft_type="lora"
        )
        self.adapter.init_peft({"max_coords_obs": obs, "task_cond": goal * 32})
        self.adapter.to(DEVICE).eval()
        self.params = {
            k: v for k, v in self.adapter.named_parameters() if v.requires_grad
        }

    def logits(self, obs, goal, tokens):
        return self.adapter(
            {"max_coords_obs": obs, "task_cond": goal * 32, "tokens": tokens}
        )

    @torch.no_grad()
    def act(self, obs, goal):
        # Fixed greedy decoding for paired tests. No future targets or teacher clock.
        a = self.adapter
        inp = {"max_coords_obs": obs, "task_cond": goal * 32}
        ctx = a._context_embedding(inp)
        kwargs = a._task_transformer_kwargs(inp)
        seq = None
        for _ in range(a.base_prior.num_tokens):
            y = a.base_prior.next_logits_from_context(
                ctx, seq, transformer_kwargs=kwargs
            )
            token = y.argmax(1, keepdim=True)
            seq = token if seq is None else torch.cat((seq, token), 1)
        return self.decode(obs, self.codes(seq))


class Coach:
    """Only used to label training states. The deployed steering policy never sees this data."""

    def __init__(self):
        with np.load(FIELD / "seed.npz") as s:
            j = s["length_starts"][1]
            self.motion = [s[k][j : j + 110] for k in ("gts", "grs", "gvs", "gavs")]
        self.drift = self.motion[0][86, 0] - self.motion[0][64, 0]
        self.drift[2] = 0

    def reference(self, phase, xy, heading, speed):
        t = phase[:, None] + np.array([0, 1, 2, 5, 7, 12, 18, 25])
        cycle = np.maximum(0, (t - 64) // 22)
        idx = t - cycle * 22
        p, q, v, w = [a[idx] for a in self.motion]
        stopped = speed < 0.1
        p[stopped] = p[stopped, :1]
        q[stopped] = q[stopped, :1]
        v[stopped] = 0
        w[stopped] = 0
        p += cycle[:, :, None, None] * self.drift
        p[..., :2] -= p[:, 0:1, 0:1, :2].copy()
        ratio = speed[:, None, None] / 2.75
        p[:, :, :, 0] += (ratio - 1) * p[:, :, 0:1, 0]
        v[:, :, :, 0] += (ratio - 1) * v[:, :, 0:1, 0]
        c, s = np.cos(heading)[:, None, None], np.sin(heading)[:, None, None]
        for a in (p, w, v):
            x, y = a[..., 0].copy(), a[..., 1].copy()
            a[..., 0] = x * c - y * s
            a[..., 1] = y * c + x * s
        p[..., :2] += xy[:, None, None, :]
        c, s = np.cos(heading / 2)[:, None, None], np.sin(heading / 2)[:, None, None]
        x, y, z, r = q.transpose(3, 0, 1, 2)
        q = np.stack(
            [x * c - y * s, y * c + x * s, z * c + r * s, r * c - z * s], axis=-1
        )
        return [a[:, 1:] for a in (p, q, v, w)]
