#include "profile.h"

QString ProfileSpec::resolution() const
{
    return QStringLiteral("%1×%2").arg(width).arg(height);
}

ProfileSpec profileSpec(Profile profile)
{
    if (profile == Profile::Clear)
        return {320, 240, 15, 180};
    return {176, 144, 25, 147};
}

QStringList encodingArguments(Profile profile, const QString &input, const QString &output)
{
    const auto p = profileSpec(profile);
    const QString videoRate = QString::number(p.videoKbps) + "k";
    // Fit using display aspect ratio, including sources with non-square pixels.
    // Even dimensions are required for YUV 4:2:0.
    const QString filter = QStringLiteral(
        "fps=%1,scale=w='max(2,2*trunc(min(%2,%3*dar)/2))':"
        "h='max(2,2*trunc(min(%3,%2/dar)/2))':flags=lanczos,"
        "setsar=1,pad=%2:%3:(ow-iw)/2:(oh-ih)/2:black")
        .arg(p.fps).arg(p.width).arg(p.height);

    return {"-hide_banner", "-nostdin", "-loglevel", "error", "-nostats",
            "-progress", "pipe:1", "-i", input,
            "-map", "0:V:0", "-map", "0:a:0?", "-map_metadata", "-1",
            "-map_chapters", "-1", "-vf", filter,
            "-c:v", "mpeg4", "-tag:v", "mp4v", "-profile:v", "0", "-level:v", "3",
            "-pix_fmt", "yuv420p", "-threads:v", "1",
            "-b:v", videoRate, "-maxrate:v", videoRate,
            "-bufsize:v", QString::number(p.videoKbps * 500),
            "-rc_init_occupancy", QString::number(p.videoKbps * 250),
            "-bf", "0", "-g", QString::number(p.fps * 2),
            "-c:a", "aac", "-profile:a", "aac_low", "-ac", "1", "-ar", "8000",
            "-b:a", "12k", "-movflags", "+faststart", "-f", "3gp", "-n", output};
}
