using KH2Trainer.Core;

internal static class GlidePreviewTests
{
    internal static void Run(Action<bool,string> check)
    {
        (float target, float carry, float factor, float floor, float cap, int start)[] constants =
            [(16,.91f,.015f,0,3,60), (20,.93f,.015f,30,2.5f,60), (24,.95f,.015f,30,2,60),
             (32,.97f,.01f,30,1,60), (64,.98f,0,30,0,20)];
        for (int rank=1;rank<=5;rank++)
        {
            var c=constants[rank-1];
            bool match=true;
            for (int height=0;height<=400;height++)
                for(int speed=0;speed<=80;speed++)
                {
                    var g=GlidePreview.At(rank,height,speed);
                    float next=(1f-c.carry)*c.target+speed*c.carry;
                    float drop=Math.Clamp((height-c.floor)*c.factor,0,c.cap);
                    match &= g.Speed==next && g.Descent==drop && g.AboveStart==(height>c.start) &&
                        g.BelowStop==(height<10) && g.Speed>=Math.Min(speed,c.target)-0.00001f &&
                        g.Speed<=Math.Max(speed,c.target)+0.00001f;
                }
            check(match,$"Glide: rank {rank}, 32,481 slider pairs including the start and stop boundaries");
        }
        check(!GlidePreview.At(4,60,8).AboveStart && GlidePreview.At(4,MathF.BitIncrement(60),8).AboveStart, "Glide: strict regular start");
        check(!GlidePreview.At(5,20,8).AboveStart && GlidePreview.At(5,MathF.BitIncrement(20),8).AboveStart, "Glide: strict special start");
        check(!GlidePreview.At(1,10,8).BelowStop && GlidePreview.At(1,MathF.BitDecrement(10),8).BelowStop, "Glide: stop is also strict");
        foreach(float n in new[]{float.NaN,float.PositiveInfinity,float.NegativeInfinity,-1f,10001f})
        {
            bool Reject(float height,float speed)
            {
                try { GlidePreview.At(1,height,speed); return false; }
                catch(ArgumentOutOfRangeException) { return true; }
            }
            check(Reject(n,1) && Reject(1,n),"Glide: reject invalid inputs "+n);
        }
    }
}
