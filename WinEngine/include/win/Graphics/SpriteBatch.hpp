#pragma once
#include <SFML/Graphics.hpp>
#include <vector>

namespace win {

class SpriteBatch {
private:
    struct Entry {
        const sf::Texture* texture;
        sf::Vertex          vertices[4];
    };

    std::vector<Entry>   m_entries;
    sf::VertexArray      m_va;

public:
    SpriteBatch(){ m_va.setPrimitiveType(sf::PrimitiveType::Triangles); }

    //------------------------------------------------------
    // Ajouter un sprite au batch
    //------------------------------------------------------
    void draw(const sf::Texture& texture,
              const sf::Vector2f& pos,
              const sf::FloatRect& texRect,
              const sf::Vector2f& size,
              const sf::Color& color = sf::Color::White){
        Entry e;
        e.texture = &texture;

        float x = pos.x, y = pos.y;
        float w = size.x, h = size.y;
        float tu = texRect.position.x, tv = texRect.position.y;
        float tw = texRect.size.x,     th = texRect.size.y;

        e.vertices[0] = { {x,     y    }, color, {tu,      tv     } };
        e.vertices[1] = { {x + w, y    }, color, {tu + tw, tv     } };
        e.vertices[2] = { {x + w, y + h}, color, {tu + tw, tv + th} };
        e.vertices[3] = { {x,     y + h}, color, {tu,      tv + th} };

        m_entries.push_back(e);
    }

    //------------------------------------------------------
    // Flush — envoie tout en un seul draw call par texture
    //------------------------------------------------------
    void flush(sf::RenderWindow& window){
        if(m_entries.empty()) return;

        // Trier par texture pour minimiser les state changes
        std::sort(m_entries.begin(), m_entries.end(),
            [](const Entry& a, const Entry& b){ return a.texture < b.texture; });

        m_va.clear();
        const sf::Texture* current = nullptr;

        auto submit = [&](){
            if(m_va.getVertexCount() == 0) return;
            sf::RenderStates states;
            states.texture = current;
            window.draw(m_va, states);
            m_va.clear();
        };

        for(auto& e : m_entries){
            if(e.texture != current){
                submit();
                current = e.texture;
            }
            // Quad → 2 triangles
            m_va.append(e.vertices[0]);
            m_va.append(e.vertices[1]);
            m_va.append(e.vertices[2]);
            m_va.append(e.vertices[0]);
            m_va.append(e.vertices[2]);
            m_va.append(e.vertices[3]);
        }
        submit();
        m_entries.clear();
    }

    void  clear()          { m_entries.clear(); }
    size_t getCount() const { return m_entries.size(); }
};

} // namespace win