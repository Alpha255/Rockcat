#include <algorithm>
#include "TextureAtlas.h"
namespace RayTracer
{
	Rect TextureAtlas::Insert(int a_width, int a_height)
	{
		
		float score1 = std::numeric_limits<float>::max();
		float score2 = std::numeric_limits<float>::max();
		
		Rect result = FindTheRectangle(Rect(a_width, a_height), score1, score2);


		if (result.height == 0.0f)
			return result;

		for (auto i = 0; i < emptyRects.size(); ++i)
		{
			if (CheckTheSplit(result, emptyRects[i]))
			{
				emptyRects.erase(emptyRects.begin() + i);
				--i;
			}
		}

		MergeRect();

		return result;
	}

	void TextureAtlas::Insert(std::vector<Rect>& a_textures, std::vector<Rect>& a_destination)
	{
		//  Maximal Rectangles Algorithms
		if (AllowReorder)
		{
			//std::sort(a_textures.begin(), a_textures.end(), nullptr);
		}
		while (!a_textures.empty())
		{
			float bestScore1 = std::numeric_limits<float>::max();
			float bestScore2 = std::numeric_limits<float>::max();
			int index = -1;
			Rect bestChoosen;
			for (int ind = 0;ind < a_textures.size();++ind)
			{
				Rect texture = a_textures[ind];
				if (texture.width == 0 || texture.height == 0)
					continue;
				float score1, score2 = 0.0f;
				Rect tempRect = FindTheRectangle(texture, score1, score2);
				if (bestScore1 > score1 || (bestScore1 == score1&&bestScore2 > score2))
				{
					bestScore1 = score1;
					bestScore2 = score2;
					index = ind;
					bestChoosen = tempRect;
					bestChoosen.width = texture.width;
					bestChoosen.height = texture.height;
				}
			}
			if (index == -1)
				break;

			for (auto i = 0; i < emptyRects.size(); ++i)
			{
				if (CheckTheSplit(bestChoosen, emptyRects[i]))
				{
					emptyRects.erase(emptyRects.begin() + i);
					--i;
				}
			}
			MergeRect();
			Rect result(bestChoosen.width, bestChoosen.width, bestChoosen.x, bestChoosen.y);
			//result.name = a_textures[index].name;
			a_destination.emplace_back(result);
			a_textures.erase(a_textures.begin() + index);
		}
	}
	Rect TextureAtlas::FindTheRectangle(const Rect & a_Texture, float & score1, float & score2)
	{
		Rect bestChoosen;
		score1 = std::numeric_limits<float>::max();
		score2 = std::numeric_limits<float>::max();
		if (heuristicPolicy == HeuristicPolicy::CP)
		{
			score1 = score2 = 0;
		}
		for (const Rect& emptyRect : emptyRects)
		{
			switch (heuristicPolicy)
			{
			case BAF:
				/// score1:area
				/// score2:bestshort
				if (emptyRect.width >= a_Texture.width&& emptyRect.height >= a_Texture.height)
				{
					if (score1 > (emptyRect.width*emptyRect.height - a_Texture.width*a_Texture.height)
						|| ((score1 == emptyRect.width*emptyRect.height - a_Texture.width*a_Texture.height)
							&& score2 > std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height)))
					{

						score1 = emptyRect.width*emptyRect.height - a_Texture.width*a_Texture.height;
						bestChoosen = emptyRect;
						score2 = std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height);
					}
				}
				break;
			case BSSF:
				/// score1:best short side
				/// score2:best long side
				if (emptyRect.width >= a_Texture.width&& emptyRect.height >= a_Texture.height)
				{
					if (score1 > std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height)
						|| ((score1 == std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height))
							&& score2 > std::max(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height)))
					{
						score1 = std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height);
						bestChoosen = emptyRect;
						score2 = std::max(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height);
					}
				}
				break;
			case BLSF:
				/// score1:best short side
				/// score2:best long side
				if (emptyRect.width >= a_Texture.width&& emptyRect.height >= a_Texture.height)
				{
					if (score2 > std::max(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height)
						|| (score2 == std::max(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height)
							&& score1 > std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height)))
					{
						score1 = std::min(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height);
						bestChoosen = emptyRect;
						score2 = std::max(emptyRect.width - a_Texture.width, emptyRect.height - a_Texture.height);
					}
				}
				break;
			case CP:

				break;
			default:
				break;
			}

		}
		return bestChoosen;
	}
	bool TextureAtlas::CheckTheSplit(const Rect & a_target, const Rect& a_Source)
	{
		if (a_target.x >= a_Source.x + a_Source.width || a_target.y >= a_Source.y + a_Source.height
			|| a_target.x + a_target.width <= a_Source.x || a_target.y + a_target.height <= a_Source.y)
		{
			return false;
		}
		if (a_target.x < a_Source.x + a_Source.width&&a_target.x + a_target.width>a_Source.x)
		{
			if (a_target.y > a_Source.y)
			{
				emptyRects.emplace_back(Rect(a_Source.width, a_target.y - a_Source.y,
					a_Source.x, a_Source.y));
			}
			if (a_target.y + a_target.height < a_Source.y + a_Source.height)
			{
				emptyRects.emplace_back(Rect(a_Source.width, a_Source.y + a_Source.height - a_target.y - a_target.height,
					a_Source.x, a_target.y + a_target.height));
			}
		}

		if (a_target.y < a_Source.y + a_Source.height&& a_target.y + a_target.height > a_Source.y)
		{
			if (a_target.x > a_Source.x)
			{
				emptyRects.emplace_back(Rect(a_target.x - a_Source.x, a_Source.height, a_Source.x, a_Source.y));
			}

			if (a_target.x + a_target.width < a_Source.x + a_Source.width)
			{
				emptyRects.emplace_back(Rect(a_Source.x + a_Source.width - a_target.x - a_target.width, a_Source.height,
					a_target.x + a_target.width, a_Source.y));
			}
		}
		return true;
	}
	void TextureAtlas::MergeRect()
	{
		for (auto t = 0; t < emptyRects.size(); ++t)
			for (auto j = t + 1; j < emptyRects.size(); ++j)
			{
				if (emptyRects[j].IsContain(emptyRects[t]))
				{
					emptyRects.erase(emptyRects.begin() + t);
					--t;
					break;
				}
				if (emptyRects[t].IsContain(emptyRects[j]))
				{
					emptyRects.erase(emptyRects.begin() + j);
					--j;
				}
			}
	}

}