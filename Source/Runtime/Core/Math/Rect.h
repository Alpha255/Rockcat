#pragma once

NAMESPACE_START(Math)

template<class T>
struct Point
{
	Point()
		: X(0), Y(0)
	{
	}

	Point(T InX, T InY)
		: X(InX), Y(InY)
	{
	}

	Point(T InValue)
		: X(InValue), Y(InValue)
	{
	}

	Point(const Point&) = default;
	Point& operator=(const Point&) = default;

	T X, Y;
};

template<class T>
class Rect
{
public:
	Rect()
		: LeftTop(0, 0), RightBottom(0, 0)
	{
	}

	Rect(T InLeft, T InTop, T InRight, T InBottom)
		: LeftTop(InLeft, InTop), RightBottom(InRight, InBottom)
	{
	}

	Rect(const Rect& Other)
		: LeftTop(Other.LeftTop), RightBottom(Other.RightBottom)
	{
	}

	Rect& operator=(const Rect&) = default;

	inline T Width() const { return RightBottom.X - LeftTop.X; }
	inline T Height() const { return RightBottom.Y - LeftTop.Y; }
	inline T Area() const { return Width() * Height(); }

	bool IsIntersect(const Rect& Other) const
	{
		return !(LeftTop.X >= Other.RightBottom.X || RightBottom.X <= Other.LeftTop.X || LeftTop.Y >= Other.RightBottom.Y || RightBottom.Y <= Other.LeftTop.Y);
	}

	bool Contains(const Point<T>& Point) const
	{
		return Point.X >= LeftTop.X && Point.X <= RightBottom.X && Point.Y >= LeftTop.Y && Point.Y <= RightBottom.Y;
	}

	void Scale(T ScaleX, T ScaleY)
	{
		LeftTop.X *= ScaleX;
		LeftTop.Y *= ScaleY;
		RightBottom.X *= ScaleX;
		RightBottom.Y *= ScaleY;
	}

	void Union(const Rect& Other)
	{
		LeftTop.X = std::min(LeftTop.X, Other.LeftTop.X);
		LeftTop.Y = std::min(LeftTop.Y, Other.LeftTop.Y);
		RightBottom.X = std::max(RightBottom.X, Other.RightBottom.X);
		RightBottom.Y = std::max(RightBottom.Y, Other.RightBottom.Y);
	}
protected:
private:
	Point<T> LeftTop;
	Point<T> RightBottom;
};

NAMESPACE_END(Math)
