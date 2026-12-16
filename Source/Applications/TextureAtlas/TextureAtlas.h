#include <vector>
#include "Rect.h"
namespace RayTracer
{
	class RAYTRACING_API TextureAtlas
	{
	public:
		enum HeuristicPolicy
		{
			BAF = 0, ///< -BAF: Positions the rectangle into the smallest free rect into which it fits.
			BSSF, ///< -BSSF: Positions the rectangle against the short side of a free rectangle into which it fits the best.
			BLSF, ///< -BLSF: Positions the rectangle against the long side of a free rectangle into which it fits the best.
			CP ///< -CP: Choosest the placement where the rectangle touches other rects as much as possible.
		};

		TextureAtlas(int a_width = 0, int a_height = 0)
			:width(a_width), height(a_height)
		{
			emptyRects.clear();
			emptyRects.emplace_back(Rect(width, height));
		}

		Rect Insert(int a_width, int a_height);
		void Insert(std::vector<Rect>&a_textures, std::vector<Rect>&a_destination);

		HeuristicPolicy GetHeuristicPolicy() const { return heuristicPolicy; }
		void SetHeuristicPolicy(HeuristicPolicy a_val) { heuristicPolicy = a_val; }
	private:
		Rect FindTheRectangle(const Rect& a_Texture, float& score1, float& score2);
		bool CheckTheSplit(const Rect & a_target, const Rect& a_Source);
		void MergeRect();
	private:
		bool AllowReorder = true;
		HeuristicPolicy heuristicPolicy = HeuristicPolicy::BSSF;
		const int width = 0;
		const int height = 0;
		std::vector<Rect> emptyRects;

	};
}