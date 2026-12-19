#pragma once

#include <QtCore/QPointF>
#include <QtCore/QLineF>
#include <QtGui/QPolygonF>

#ifdef WIN32
# define WIN32_LEAN_AND_MEAN
# define NOMINMAX
# include <windows.h>
#endif

#ifndef M_PI
# define M_PI  3.14159265358979323846
#endif

class QDomElement;
class QDomDocument;

class XPolygon : public QPolygonF
{
  public:
    enum EType
    {
      eEdition = 0,
      eFinalized
    };

  public:
    virtual ~XPolygon() {}

    void computeData();
    virtual void clear();

    const QPointF &getCentroid()  const { return centroid; }
    const qreal   &getArea()      const { return area; }
    const qreal   &getRadius()    const { return radius; }

    virtual void draw() const;
    virtual void drawBackground() const;
    void drawHandles() const;

    virtual void save(QDomDocument &doc, QDomElement &parentNode, const int level) const;
    virtual void load(QDomElement &node);

  protected:
    QPointF centroid;
    qreal area = 0.;
    qreal radius = 0.;
    EType type = eEdition;
};
