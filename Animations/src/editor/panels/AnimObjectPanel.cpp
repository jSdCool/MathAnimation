#include "editor/panels/AnimObjectPanel.h"
#include "editor/imgui/ImGuiExtended.h"
#include "editor/timeline/ImGuiTimeline.h"
#include "editor/timeline/Timeline.h"
#include "animation/Animation.h"
#include "animation/AnimationManager.h"
#include "utils/FontAwesome.h"
#include "renderer/TextureCache.h"

#include <imgui.h>

namespace MathAnim
{
	namespace AnimObjectPanel
	{
		constexpr float buttonHeight = 90.0f;
		constexpr float animPreviewIconWidth = 115.0f;

		std::vector<std::vector<TextureHandle>> previewAnimations;
		TextureHandle simple;
		void init()
		{
			// gif = TextureCache::loadGif("./assets/images/move_to.gif");
			previewAnimations.emplace_back();// None = 0,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/move_to.gif"));// MoveTo,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/create.gif"));// Create,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/un-create.gif"));// UnCreate,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/fade in.gif"));// FadeIn,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/fade out.gif"));// FadeOut,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/replacement.gif"));// Transform, **
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/rotate.gif"));// RotateTo,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/stroke color.gif"));// AnimateStrokeColor,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/fill color.gif"));// AnimateFillColor,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/stroke width.gif"));// AnimateStrokeWidth,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/shift.gif"));// Shift,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/circumscribe.gif"));// Circumscribe,
			previewAnimations.push_back(TextureCache::loadGif("./assets/images/scale.gif"));// AnimateScale,
			previewAnimations.emplace_back();// Length
		}

		void update()
		{
			ImGui::Begin("Animations");

			ImVec2 availableRegion = ImGui::GetContentRegionAvail();
			for (uint32 i = 1; i < (uint32)AnimTypeV1::Length; i++)
			{
				const char* name = Animation::getAnimationName((AnimTypeV1)i);
				ImGui::PushID(name);

				ImGuiExtended::IconButton(ICON_FA_BOOK_DEAD, name, ImVec2(availableRegion.x - animPreviewIconWidth, 0.0f));

				if (ImGui::BeginDragDropSource())
				{
					static TimelinePayload payloadData;
					payloadData.animType = (AnimTypeV1)i;
					ImGui::SetDragDropPayload(ImGuiTimeline_DragDropSegmentPayloadId(), &payloadData, sizeof(payloadData), ImGuiCond_Once);
					ImGuiExtended::IconButton(ICON_FA_BOOK_DEAD, name, ImVec2(availableRegion.x - animPreviewIconWidth, 0.0f));
					ImGui::EndDragDropSource();
				}
				ImGui::PopID();

				// Get button size
				ImVec2 buttonSize = ImGui::GetItemRectSize();
				ImGui::SameLine();
				ImGuiExtended::Icon(ICON_FA_QUESTION_CIRCLE, false, buttonSize.y);
				if (ImGui::IsItemHovered()) {
					ImGui::BeginTooltip();
					int frame = ImGui::GetFrameCount()/6;
					std::vector<TextureHandle> &gif = previewAnimations[i];
					uint32 textureID = TextureCache::getTexture(gif[frame%gif.size()]).graphicsId;
					ImGui::Text("%s",(Animation::getAnimationToolTip(static_cast<AnimTypeV1>(i))).c_str());
					ImGui::Image(reinterpret_cast<ImTextureID>(static_cast<intptr_t>(textureID)), ImVec2(256,144), ImVec2(0,0) ,ImVec2(1,1),ImVec4(1, 1, 1, 1));
					ImGui::EndTooltip();
				}
			}

			ImGui::End();
		}

		void free()
		{
			for (auto &gif : previewAnimations) {
				for (TextureHandle t:gif) {
					TextureCache::unloadTexture(t);
				}
			}
		}
	}
}