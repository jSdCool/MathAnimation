#include "renderer/TextureCache.h"
#include <stb/stb_image.h>

namespace MathAnim
{
	struct CachedTexture
	{
		Texture texture;
		uint32 refCount;
		std::filesystem::path absPath;
		bool isLoading;
	};

	namespace TextureCache
	{
		static std::unordered_map<std::filesystem::path, TextureHandle> cachedTexturePaths = {};
		static std::unordered_map<TextureHandle, CachedTexture> cachedTextures = {};

		static std::unordered_map<TextureHandle, std::filesystem::path> deadTextures = {};
		static uint64 textureHandleCounter;

		// -------------------- Internal Functions --------------------
		static inline std::filesystem::path stringToAbsPath(const std::string& path) { return std::filesystem::absolute(path).make_preferred(); }
		static TextureHandle getCachedTextureFor(const std::filesystem::path& absPath);
		static TextureHandle cacheTexture(const std::filesystem::path& absolutePath, const Texture& texture, bool isLoading);

		void init()
		{
			cachedTexturePaths = {};
			cachedTextures = {};
			textureHandleCounter = 0;
		}

		std::vector<TextureHandle> loadGif(const std::string& imageFilepath, const TextureLoadOptions& options) {
			std::filesystem::path absolutePath = stringToAbsPath(imageFilepath);
			g_logger_info("Loading gif '{}'", absolutePath);

			std::ifstream gifFileInputStream(absolutePath, std::ios::binary);
			if (!gifFileInputStream.is_open()) {
				g_logger_info("Could not open gif file '{}'", absolutePath);
				return {};
			}
			auto fileSize = static_cast<std::streamsize>(std::filesystem::file_size(absolutePath));
			stbi_uc const *fileDataBuffer = new stbi_uc[fileSize];
			gifFileInputStream.read((char*)fileDataBuffer, fileSize);
			gifFileInputStream.close();

			int *delays_ptr = nullptr;
			int width, height, numberOfFrames, channels;
			stbi_set_flip_vertically_on_load(true);
			stbi_uc * pixelData = stbi_load_gif_from_memory(fileDataBuffer,static_cast<int>(fileSize), &delays_ptr, &width, &height, &numberOfFrames, &channels,4);

			if (pixelData == nullptr) {
				g_logger_error("STB failed to load gif: '{}'\n-> STB Failure Reason: '{}'", absolutePath, stbi_failure_reason());
				return {};
			}
			uint32 frameSize = width * height * channels;

			std::vector<TextureHandle> textureHandles;

			for (int i=0;i<numberOfFrames;i++) {
				std::filesystem::path loopPath = absolutePath;
				loopPath.append("_"+std::to_string(i));
				TextureHandle cachedHandle = getCachedTextureFor(loopPath);
				if (cachedHandle == NULL_TEXTURE_HANDLE) {//18446744073709551615
					Texture texture;
					texture.fileData = pixelData + i*frameSize;
					texture.magFilter = options.magFilter;
					texture.minFilter = options.minFilter;
					texture.wrapS = options.wrapS;
					texture.wrapT = options.wrapT;
					texture.width = width;
					texture.height = height;
					//apparently very important
					texture.swizzleFormat[0] = ColorChannel::Red;
					texture.swizzleFormat[1] = ColorChannel::Green;
					texture.swizzleFormat[2] = ColorChannel::Blue;
					texture.swizzleFormat[3] = ColorChannel::Alpha;
					TextureUtil::generateFromMemory(texture, channels);
					textureHandles.push_back( cacheTexture(loopPath, texture, false));
					//just for safety, this should no longer be necessary
					texture.fileData = nullptr;
				} else {
					textureHandles.push_back(cachedHandle);
				}
			}
			stbi_image_free(pixelData);
			if (delays_ptr) {
				stbi_image_free(delays_ptr);
			}
			delete[] fileDataBuffer;
			return textureHandles;
		}

		TextureHandle loadTexture(const std::string& imageFilepath, const TextureLoadOptions& options)
		{
			std::filesystem::path absolutePath = stringToAbsPath(imageFilepath);
			TextureHandle cachedHandle = getCachedTextureFor(absolutePath);
			if (cachedHandle != NULL_TEXTURE_HANDLE)
			{
				return cachedHandle;
			}

			g_logger_info("Caching texture '{}'", absolutePath);

			// Load the texture since it does not exist
			Texture texture = TextureBuilder()
				.setFilepath(imageFilepath.c_str())
				.setMagFilter(options.magFilter)
				.setMinFilter(options.minFilter)
				.setWrapS(options.wrapS)
				.setWrapT(options.wrapT)
				.generateFromFile();

			return cacheTexture(absolutePath, texture, false);
		}

		static void finishLoadingTexture(const Texture& texture)
		{
			for (auto& [key, value] : cachedTextures)
			{
				if (value.texture.path == texture.path)
				{
					value.isLoading = false;
					value.texture = texture;
					return;
				}
			}
		}

		TextureHandle lazyLoadTexture(const std::string& imageFilepath, const TextureLoadOptions& options)
		{
			std::filesystem::path absolutePath = stringToAbsPath(imageFilepath);
			TextureHandle cachedHandle = getCachedTextureFor(absolutePath);
			if (cachedHandle != NULL_TEXTURE_HANDLE)
			{
				return cachedHandle;
			}

			g_logger_info("Lazy loading texture '{}'", absolutePath);

			Texture texture = TextureBuilder()
				.setFilepath(imageFilepath.c_str())
				.setMagFilter(options.magFilter)
				.setMinFilter(options.minFilter)
				.setWrapS(options.wrapS)
				.setWrapT(options.wrapT)
				.generateLazyFromFile(finishLoadingTexture);

			return cacheTexture(absolutePath, texture, true);
		}

		void unloadTexture(TextureHandle handle)
		{
			if (isNull(handle))
			{
				return;
			}

			auto textureIter = cachedTextures.find(handle);
			if (textureIter != cachedTextures.end())
			{
				// NOTE: This should never be hit because of the next block of statements
				//       but it's good to have the assertion documented in code since this
				//       isn't in a critical path
				if (textureIter->second.refCount == 0)
				{
					g_logger_error("Attempted to unload a texture that has already been unloaded. Texture: '{}'", textureIter->second.absPath);
					return;
				}

				textureIter->second.refCount--;
				if (textureIter->second.refCount == 0)
				{
					g_logger_info("Unloading cached texture '{}'", textureIter->second.absPath);

					// Delete the filepath -> handle mapping
					auto handleIter = cachedTexturePaths.find(textureIter->second.absPath);
					if (handleIter != cachedTexturePaths.end())
					{
						cachedTexturePaths.erase(handleIter);
					}

					// Store the dead texture filepath for recall when debugging
					deadTextures[handle] = textureIter->second.absPath;

					// Delete the actual GPU texture and the handle -> texture mapping
					textureIter->second.texture.destroy();
					cachedTextures.erase(textureIter);
				}
			}
			else
			{
				auto deadTextureHandle = deadTextures.find(handle);
				if (deadTextureHandle != deadTextures.end())
				{
					g_logger_warning("Tried to unload a dead texture. The texture has already been unloaded '{}'.", deadTextureHandle->second);
				}
				else
				{
					g_logger_warning("Tried to unload unknown texture handle '{}'", handle);
				}
			}
		}

		const Texture& getTexture(TextureHandle textureHandle)
		{
			auto textureHandleIter = cachedTextures.find(textureHandle);
			if (textureHandleIter != cachedTextures.end() && !textureHandleIter->second.isLoading)
			{
				return textureHandleIter->second.texture;
			}

			if (!isNull(textureHandle))
			{
				g_logger_error("Texture with handle '{}' not cached.", textureHandle);
			}

			static Texture dummy = {};
			return dummy;
		}

		bool isTextureLoaded(TextureHandle textureHandle)
		{
			auto textureHandleIter = cachedTextures.find(textureHandle);
			if (textureHandleIter != cachedTextures.end())
			{
				return !textureHandleIter->second.isLoading;
			}

			if (!isNull(textureHandle))
			{
				g_logger_error("Texture with handle '{}' not cached.", textureHandle);
			}

			return false;
		}

		void free()
		{
			cachedTexturePaths.clear();
			cachedTexturePaths = {};
			deadTextures.clear();
			deadTextures = {};

			// Destroy all GPU resources
			for (auto& [key, value] : cachedTextures)
			{
				value.texture.destroy();
			}
			cachedTextures.clear();
			cachedTextures = {};
		}

		// -------------------- Internal Functions --------------------
		static TextureHandle getCachedTextureFor(const std::filesystem::path& absolutePath)
		{
			auto textureHandleIter = cachedTexturePaths.find(absolutePath);
			if (textureHandleIter != cachedTexturePaths.end())
			{
				// Texture is already loaded: Increase ref count then return
				auto textureIter = cachedTextures.find(textureHandleIter->second);
				g_logger_assert(textureIter != cachedTextures.end(), "Somehow a TextureHandle was cached but the corresponding Texture data was not cached. This should never be hit.");
				textureIter->second.refCount++;
				return textureHandleIter->second;
			}

			return NULL_TEXTURE_HANDLE;
		}

		static TextureHandle cacheTexture(const std::filesystem::path& absolutePath, const Texture& texture, bool isLoading)
		{
			CachedTexture newEntry;
			newEntry.texture = texture;

			TextureHandle handle = textureHandleCounter++;

			// Cache the path
			cachedTexturePaths[absolutePath] = handle;

			// Cache the texture data
			newEntry.absPath = absolutePath;
			newEntry.refCount = 1;
			newEntry.isLoading = isLoading;
			cachedTextures[handle] = newEntry;

			return handle;
		}
	}
}