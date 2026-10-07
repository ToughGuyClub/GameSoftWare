#pragma once

namespace RenderShaders
{
    const char* vertex = R"GLSL(
#version 330 core
        layout(location = 0) in vec2 position;
        layout(location = 1) in vec2 texcoord;
        layout(location = 2) in vec4 color;
        layout(location = 3) in float material;
        layout(location = 4) in float vertexTextureSlot;
        layout(location = 5) in float vertexTextureMode;
        out vec2 uv;
        out vec2 pixel;
        out vec4 tint;
        flat out int surface;
        flat out int textureSlot;
        flat out int textureMode;
        void main()
        {
            vec2 screen = position;
            pixel = screen;
            uv = texcoord;
            tint = color;
            surface = int(material);
            textureSlot = int(vertexTextureSlot);
            textureMode = int(vertexTextureMode);
            gl_Position = vec4(screen.x / 640. - 1., 1. - screen.y / 400., 0, 1);
        }
    )GLSL";
    const char* fragment = R"GLSL(
#version 330 core
        in vec2 uv;
        in vec2 pixel;
        in vec4 tint;
        flat in int surface;
        out vec4 frag;
        uniform sampler2D images[8];
        flat in int textureSlot;
        flat in int textureMode;
        uniform int world;
        uniform float time;
        uniform int lightCount;
        uniform vec4 lightPos[24];
        uniform vec4 lightColor[24];
        // GLSL 3.30 sampler 배열은 상수 인덱스로 접근한다.
        vec4 SampleImage(vec2 dx, vec2 dy)
        {
            if (textureSlot == 0)
                return textureGrad(images[0], uv, dx, dy);
            if (textureSlot == 1)
                return textureGrad(images[1], uv, dx, dy);
            if (textureSlot == 2)
                return textureGrad(images[2], uv, dx, dy);
            if (textureSlot == 3)
                return textureGrad(images[3], uv, dx, dy);
            if (textureSlot == 4)
                return textureGrad(images[4], uv, dx, dy);
            if (textureSlot == 5)
                return textureGrad(images[5], uv, dx, dy);
            if (textureSlot == 6)
                return textureGrad(images[6], uv, dx, dy);
            if (textureSlot == 7)
                return textureGrad(images[7], uv, dx, dy);
            return vec4(1);
        }
        float hash(vec2 p)
        {
            return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
        }
        float noise(vec2 p)
        {
            vec2 cell = floor(p);
            vec2 f = fract(p);
            f = f * f * (3.0 - 2.0 * f);
            return mix(mix(hash(cell), hash(cell + vec2(1, 0)), f.x),
                       mix(hash(cell + vec2(0, 1)), hash(cell + vec2(1, 1)), f.x), f.y);
        }
        void main()
        {
            // 텍스처 선택 분기 전에 미분을 계산하여 경계에서도 필터링을 유지한다.
            vec2 uvDx = dFdx(uv), uvDy = dFdy(uv);
            vec4 c = tint;
            if (surface == 5)
            {
                float t = time + tint.a;
                float height = 1.0 - uv.y;
                float x = uv.x * 2.0 - 1.0;
                float flow = noise(vec2(x * 4.0, height * 7.0 - t * 3.0));
                float curl = sin(height * 11.0 - t * 4.0) * height * .12;
                float width = max(.01, (.64 - height) * .75 + (flow - .5) * .24);
                float fire = (1.0 - smoothstep(width * .4, width + .09, abs(x + curl))) *
                             (1.0 - smoothstep(.55, .76, height)) * smoothstep(0.0, .05, height);
                float core = (1.0 - smoothstep(0.0, .21, abs(x + curl))) * (1.0 - smoothstep(.05, .48, height));
                float smoke = smoothstep(.38, .65, height) * (1.0 - smoothstep(.7, 1.0, height)) *
                              (1.0 - smoothstep(.12, .5, abs(x + curl))) * flow * .30;
                float alpha = fire + smoke * (1.0 - fire);
                vec3 hot = mix(vec3(2.4, .36, .055), vec3(3.0, 2.1, .5), core);
                c = vec4(mix(vec3(.22, .25, .26), hot, fire / max(alpha, .001)), alpha);
            }
            if (textureMode > 0)
            {
                vec4 t = SampleImage(uvDx, uvDy);
                if (textureMode == 2 && t.r > .65 && t.b > .65 && t.g < .38)
                    discard;
                c *= t;
            }
            if (c.a < .01)
                discard;
            if (surface == 1)
            {
                vec2 p = uv * vec2(5., 8.);
                float row = floor(p.y);
                p.x += mod(row, 2.) * .5;
                vec2 edge = fract(p);
                float mortar = step(.035, edge.x) * step(.06, edge.y);
                float brick = .82 + hash(floor(p)) * .27;
                float grain = .91 + .18 * hash(floor(uv * 240.));
                c.rgb *= mix(.46, brick, mortar) * grain;
                c.rgb *= mix(.7, 1., smoothstep(0., .2, uv.y));
            }
            else if (surface == 2)
            {
                float rust = step(.65, hash(floor(uv * 14.)));
                c.rgb = mix(c.rgb, c.rgb * vec3(1.3, .65, .35), rust * .6);
                c.rgb *= .87 + .2 * sin(uv.x * 90.);
            }
            else if (surface == 3)
            {
                c.rgb *= .91 + .16 * hash(floor(uv * 180.));
            }
            else if (surface == 6)
            {
                // 바닥의 월드 UV에 고정하여 카메라 이동과 무관하게 흐르는 물결.
                float wave = sin(uv.x * 8.0 + uv.y * 5.0 - time * 2.1) * .5 + sin(uv.x * -4.0 + uv.y * 10.0 + time * 1.3) * .5;
                float ripple = smoothstep(.6, 1.0, wave);
                float grain = noise(uv * 3.0 + vec2(time * .06, 0));
                c.rgb = mix(vec3(.045, .12, .16), vec3(.10, .29, .33), grain) + ripple * vec3(.12, .20, .22);
            }
            if (world == 1 && surface != 4 && surface != 5)
            {
                vec3 illumination = vec3(.62, .71, .82);
                for (int i = 0; i < lightCount; ++i)
                {
                    float d = length((pixel - lightPos[i].xy) * vec2(1., 1.35)) / lightPos[i].z;
                    float falloff = pow(max(0., 1. - d), 2.);
                    illumination += lightColor[i].rgb * lightPos[i].w * falloff;
                }
                c.rgb *= illumination;
            }
            frag = c;
        }
    )GLSL";
    const char* postVertex = R"GLSL(
#version 330 core
        out vec2 uv;
        void main()
        {
            vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
            uv = p;
            gl_Position = vec4(p * 2. - 1., 0, 1);
        }
    )GLSL";
    const char* postFragment = R"GLSL(
#version 330 core
        in vec2 uv;
        out vec4 frag;
        uniform sampler2D source;
        uniform sampler2D bloom;
        uniform int mode;
        uniform vec2 direction;
        uniform float time;
        vec3 tone(vec3 x)
        {
            return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.);
        }
        void main()
        {
            if (mode == 0)
            {
                vec3 c = texture(source, uv).rgb;
                float b = max(c.r, max(c.g, c.b));
                frag = vec4(c * smoothstep(.68, 1.35, b), 1);
                return;
            }
            if (mode == 1)
            {
                vec3 c = texture(source, uv).rgb * .227027;
                c += (texture(source, uv + direction * 1.384615).rgb + texture(source, uv - direction * 1.384615).rgb) *
                     .316216;
                c += (texture(source, uv + direction * 3.230769).rgb + texture(source, uv - direction * 3.230769).rgb) *
                     .070270;
                frag = vec4(c, 1);
                return;
            }
            vec3 c = texture(source, uv).rgb + texture(bloom, uv).rgb * .48;
            c = tone(c * 1.12);
            c = mix(vec3(dot(c, vec3(.2126, .7152, .0722))), c, .9);
            float vig = 1. - .28 * smoothstep(.25, .74, length(uv - .5));
            float noise = fract(sin(dot(uv + fract(time * .02), vec2(12.9898, 78.233))) * 43758.5453) - .5;
            frag = vec4(c * vig + noise * .006, 1);
        }
    )GLSL";
}
