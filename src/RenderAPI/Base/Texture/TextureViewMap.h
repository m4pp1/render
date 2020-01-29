#pragma once
#include <stdafx.h>
#include "RenderAPI/Base/Texture/TextureView.h"

// requires TOwnerResource functions: 
// - TViewResource* CreateTextureViewResource(const TextureViewData& data);
// - void DestroyViewResource(TViewResource* view);
template<typename TOwnerResource, typename TViewResource>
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

    // exposing manual function rather than a dtor simplifies ordering in owner class
    void Release()
    {
        for (std::pair<const TextureViewData, TViewResource*>& data : m_dataToView)
            m_owner->DestroyTextureViewResource(data.second);

        m_dataToView.clear();
    }

    TViewResource* Get(const TextureViewData& data)
    {
        TViewResource* view = Find(data);

        if (!view)
        {
            view = m_owner->CreateTextureViewResource(data);
            assert(view);
            m_dataToView[data] = view;
        }

        return view;
    }

private:
    TViewResource* Find(const TextureViewData& find) const
    {
        #if 0 // use this once we get a simpler type to compare against
        TDataToSRV::const_iterator iter = std::find(m_dataToSRV.begin(), m_dataToSRV.end(), find);
        return (iter != m_dataToSRV.end()) ? iter->second : nullptr;
        #else
        for (const std::pair<const TextureViewData, TViewResource*>& data : m_dataToView)
            if (data.first == find)
                return data.second;

        return nullptr;
        #endif
    }

    TOwnerResource* m_owner;
    typedef std::map<TextureViewData, TViewResource*> TDataToView; // clearly a map is a bit mad, but it's a start
    TDataToView m_dataToView;
};
