Texture2D t : register(t0); SamplerState s : register(s0);
struct V { float4 p : SV_Position; float2 u : TEXCOORD; };
V vs(uint i : SV_VertexID) { V o; o.u = float2(i & 1, i >> 1); o.p = float4(o.u.x * 2 - 1, 1 - o.u.y * 2, 0, 1); return o; }
float4 ps(V v) : SV_Target { float2 z; t.GetDimensions(z.x, z.y); float2 q = v.u * z, w = fwidth(q), f = floor(q) + .5; float2 d = q - f; q = f + clamp(d / max(w, .001) * .5 + sign(d) * max(0, abs(d) - .5 + w * .5) / max(w, .001) * .5, -.5, .5) * step(w, 1) + d * step(1.0001, w); return t.Sample(s, q / z); }
