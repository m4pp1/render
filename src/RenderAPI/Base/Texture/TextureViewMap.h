#pragma once
#include <stdafx.h>
#include "RenderAPI/Base/Texture/TextureView.h"

// requires TOwnerResource functions: 
// - void CreateTextureViewResource(const TextureViewData& data, TViewResource* view);
// - void DestroyTextureViewResource(TViewResource* view);
template<typename TOwnerResource, typename TViewResource, typename TGetResource>
class TextureViewMap
{
public:
    TextureViewMap(TOwnerResource* owner)
        : m_owner(owner)
    {
    }

    ~TextureViewMap()
    {
        assert(m_dataToView.size() == 0);
    }

    TGetResource Get(const TextureViewData& key)
    {
        for (const std::pair<const TextureViewData, TViewResource>& data : m_dataToView)
            if (data.first == key)
            {
                return data.second;
            }

        TViewResource view;
        m_owner->CreateTextureViewResource(key, &view);
        m_dataToView[key] = view;

        return m_dataToView[key];
    }

    // exposing manual function rather than a dtor simplifies ordering in owner class
    void Release()
    {
        for (std::pair<const TextureViewData, TViewResource>& data : m_dataToView)
            m_owner->DestroyTextureViewResource(data.second);

        m_dataToView.clear();
    }
    bool IsEmpty() const { return m_dataToView.size() == 0; }

protected:
    TOwnerResource* m_owner;
    typedef std::map<TextureViewData, TViewResource> TDataToView; // clearly a map is a bit mad, but it's a start
    TDataToView m_dataToView;
};
