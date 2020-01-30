#pragma once
#include <stdafx.h>
#include "RenderAPI/Base/Texture/TextureView.h"

// requires TOwnerResource functions: 
// - void CreateTextureViewResource(const TextureViewData& data, TViewResource& view);
// - void DestroyTextureViewResource(TViewResource* view);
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
        for (std::pair<const TextureViewData, TViewResource>& data : m_dataToView)
            m_owner->DestroyTextureViewResource(data.second);

        m_dataToView.clear();
    }

    TViewResource Get(const TextureViewData& data)
    {
        TViewResource view;
        if (!Find(data, view))
        {
            m_owner->CreateTextureViewResource(data, &view);
            //annoyingly, we can't do this: assert(view);
            m_dataToView[data] = view;
        }

        return view;
    }

    bool IsEmpty() const { return m_dataToView.size() == 0; }

private:
    bool Find(const TextureViewData& find, TViewResource& result) const
    {
        #if 0 // use this once we get a simpler type to compare against
        TDataToSRV::const_iterator iter = std::find(m_dataToSRV.begin(), m_dataToSRV.end(), find);
        return (iter != m_dataToSRV.end()) ? iter->second : nullptr;
        #else
        for (const std::pair<const TextureViewData, TViewResource>& data : m_dataToView)
            if (data.first == find)
            {
                result = data.second;
                return true;
            }

        return false;
        #endif
    }

    TOwnerResource* m_owner;
    typedef std::map<TextureViewData, TViewResource> TDataToView; // clearly a map is a bit mad, but it's a start
    TDataToView m_dataToView;
};
