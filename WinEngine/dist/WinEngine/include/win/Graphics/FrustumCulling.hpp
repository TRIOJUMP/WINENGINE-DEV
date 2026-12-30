#pragma once
#include <SFML/Graphics.hpp>
#include <vector>

namespace win {

class FrustumCulling {
private:
    sf::FloatRect m_view;

public:
    //------------------------------------------------------
    // Mettre à jour la zone visible — appeler chaque frame
    //------------------------------------------------------
    void update(const sf::RenderWindow& window){
        sf::View v = window.getView();
        sf::Vector2f center = v.getCenter();
        sf::Vector2f size   = v.getSize();
        m_view = sf::FloatRect(
            { center.x - size.x / 2.f, center.y - size.y / 2.f },
            { size.x, size.y }
        );
    }

    void update(const sf::View& view){
        sf::Vector2f center = view.getCenter();
        sf::Vector2f size   = view.getSize();
        m_view = sf::FloatRect(
            { center.x - size.x / 2.f, center.y - size.y / 2.f },
            { size.x, size.y }
        );
    }

    //------------------------------------------------------
    // Vérifier si un rect est visible
    //------------------------------------------------------
    bool isVisible(const sf::FloatRect& bounds) const {
        return m_view.findIntersection(bounds).has_value();
    }

    bool isVisible(const sf::Vector2f& pos, const sf::Vector2f& size) const {
        return isVisible(sf::FloatRect(pos, size));
    }

    bool isVisible(const sf::Vector2f& pos, float radius) const {
        return isVisible(sf::FloatRect(
            { pos.x - radius, pos.y - radius },
            { radius * 2.f,   radius * 2.f   }
        ));
    }

    //------------------------------------------------------
    // Filtrer une liste d'entités — retourne uniquement les visibles
    //------------------------------------------------------
    template<typename T>
    std::vector<T*> filter(std::vector<T*>& entities,
                           std::function<sf::FloatRect(T*)> getBounds) const {
        std::vector<T*> result;
        result.reserve(entities.size());
        for(auto* e : entities)
            if(isVisible(getBounds(e)))
                result.push_back(e);
        return result;
    }

    const sf::FloatRect& getView() const { return m_view; }
};

} // namespace win