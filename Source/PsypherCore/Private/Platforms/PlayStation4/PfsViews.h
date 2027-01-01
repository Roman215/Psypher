#pragma once

#include "Foundation/Aes.h"
#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"

namespace Psypher::PlayStation4
{
	/** An encrypted PFS image read plain: AES-XTS in 4 KB sectors, each numbered from the image's start, the first block left plain. */
	FByteSourcePtr MakeDecryptedImage(FByteSourcePtr Encrypted, const FAesXts128& Cipher, uint32 BlockSize);

	/**
	 * A PFSC image (an image compressed in blocks) read unpacked: its header, a table of where each block's stored
	 * bytes begin, and each block stored whole, zlib-packed, or (stored larger than a block) a gap no file uses.
	 */
	TResult<FByteSourcePtr> OpenCompressedImage(FByteSourcePtr Stored);
}
