#include "stdafx.h"
#include "SceneGraph.h"
#include "Renderer.h"

void SceneGraph::Render(Renderer& renderer, ScenePass pass, Vec2 camera, float time)
{
    Collect(pass, camera);
    Traversal guard(traversing);
    std::vector<SceneLight> lights;
    if (pass == ScenePass::World)
    {
        for (const Item& item : items)
        {
            item.actor->EmitLights(lights, {item.origin, time, lights});
        }
        for (const SceneLight& light : lights)
        {
            renderer.Light(light.position, light.color, light.radius, light.strength);
        }
    }
    bool shadowsDrawn = pass != ScenePass::World;
    for (const Item& item : items)
    {
        // 지면(10) 뒤, 데칼/본체(30/40) 앞에 그림자를 합성한다.
        if (!shadowsDrawn && item.actor->Layer() >= 30)
        {
            for (const Item& shadow : items)
            {
                if (!shadow.actor->VisibleInHierarchy())
                {
                    continue;
                }
                renderer.SetClip(shadow.clip);
                shadow.actor->DrawShadow(renderer, {shadow.origin, time, lights});
            }
            shadowsDrawn = true;
        }
        if (!item.actor->VisibleInHierarchy())
        {
            continue;
        }
        renderer.SetClip(item.clip);
        item.actor->Draw(renderer, {item.origin, time, lights});
    }
    renderer.ResetClip();
}
