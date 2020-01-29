#pragma once
#include <stdafx.h>
#include "RenderAPI/Base/Texture/TextureView.h"

// requires a global functions: 
// - TViewResource* CreateTextureViewResource(TOwnerResource* owner, const TextureViewData& data);
// - void DestroyViewResource(TOwnerResource* owner, TViewResource* view);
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
        for (std::pair<const TextureViewData, ID3D11ShaderResourceView*>& data : m_dataToView)
            DestroyTextureViewResource(m_owner, data.second);

        m_dataToView.clear();
    }

    TViewResource* Get(const TextureViewData& data)
    {
        TViewResource* view = Find(data);

        if (!view)
        {
            view = CreateTextureViewResource(m_owner, data);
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
