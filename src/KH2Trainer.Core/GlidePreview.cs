namespace KH2Trainer.Core;

/// <summary>One forward-glide calculation before the final time-step scaling. No scene query or write.</summary>
public readonly record struct GlidePreview(float Speed, float Descent, bool AboveStart, bool BelowStop)
{
    public static GlidePreview At(int rank, float height, float speed)
    {
        if (!float.IsFinite(height) || height is < 0 or > 10000) throw new ArgumentOutOfRangeException(nameof(height));
        if (!float.IsFinite(speed) || speed is < 0 or > 1000) throw new ArgumentOutOfRangeException(nameof(speed));
        float Field(int offset) => MovementLevels.Value(rank, offset);
        // 423920 takes the length of the incoming motion vector. 4237A0 uses
        // the nonnegative separation between the surface and character.
        float carry = Field(48);
        float next = (1f - carry) * Field(32) + speed * carry;
        float descent = Math.Min(Math.Max(height - Field(40), 0f) * Field(36), Field(44));
        return new(next, descent, height > Field(52), height < Field(56));
    }
}
