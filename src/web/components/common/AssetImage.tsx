import React, { memo, useEffect, useState } from 'react';
import {
  FOLIO_ASSET_PREFIX,
  getCachedAssetUrlSync,
  resolveAssetUrl,
} from '../../core/storage';

interface AssetImageProps extends React.ImgHTMLAttributes<HTMLImageElement> {
  src: string;
}

export const AssetImage: React.FC<AssetImageProps> = memo(({ src, alt = '', decoding = 'async', ...rest }) => {
  const [resolvedSrc, setResolvedSrc] = useState<string>(() => getCachedAssetUrlSync(src));

  useEffect(() => {
    let active = true;
    const syncUrl = getCachedAssetUrlSync(src);
    setResolvedSrc(syncUrl);

    if (!src.startsWith(FOLIO_ASSET_PREFIX) || syncUrl) {
      return;
    }

    resolveAssetUrl(src).then((url) => {
      if (active) setResolvedSrc(url);
    });

    return () => {
      active = false;
    };
  }, [src]);

  if (!resolvedSrc) {
    return <div className={`bg-[var(--sidebar-bg)] ${rest.className ?? ''}`} aria-hidden="true" />;
  }

  return <img src={resolvedSrc} alt={alt} decoding={decoding} referrerPolicy="no-referrer" {...rest} />;
});

AssetImage.displayName = 'AssetImage';
