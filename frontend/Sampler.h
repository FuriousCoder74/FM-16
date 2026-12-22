// A session stays open across monitoring and recording. The delegate never accesses the guest.
#import <CoreMedia/CoreMedia.h>

@interface SamplerInput : NSObject <AVCaptureAudioDataOutputSampleBufferDelegate> {
    AVCaptureSession *session;
    std::vector<Byte> pending;
    BOOL failed, dropped;
}
- (void)start:(AVCaptureDevice *)device queue:(dispatch_queue_t)queue;
- (void)stop:(dispatch_queue_t)queue;
- (BOOL)drain:(std::vector<Byte> &)bytes monitoring:(BOOL)monitoring;
- (void)receive:(CMSampleBufferRef)sample;
@end

@implementation SamplerInput
- (void)start:(AVCaptureDevice *)device queue:(dispatch_queue_t)queue {
    dispatch_async(queue, ^{
        @autoreleasepool {
            NSError *error = nil;
            AVCaptureDeviceInput *source = [AVCaptureDeviceInput deviceInputWithDevice:device error:&error];
            AVCaptureAudioDataOutput *output = [AVCaptureAudioDataOutput new];
            self->session = [AVCaptureSession new];
            if (source && [self->session canAddInput:source]) {
                [self->session addInput:source];
                if ([self->session canAddOutput:output]) {
                    [self->session addOutput:output];
                    output.audioSettings = @{
                        AVFormatIDKey:@(kAudioFormatLinearPCM), AVSampleRateKey:@22050,
                        AVNumberOfChannelsKey:@1, AVLinearPCMBitDepthKey:@16,
                        AVLinearPCMIsFloatKey:@NO, AVLinearPCMIsBigEndianKey:@NO,
                        AVLinearPCMIsNonInterleaved:@NO
                    };
                    [output setSampleBufferDelegate:self queue:queue];
                    [self->session startRunning];
                    if (self->session.running) return;
                }
            }
            NSLog(@"Sampler input unavailable %@", error);
            @synchronized (self) { self->failed = YES; }
        }
    });
}
- (void)stop:(dispatch_queue_t)queue {
    dispatch_async(queue, ^{
        [self->session stopRunning];
        self->session = nil;
    });
}
- (void)captureOutput:(AVCaptureOutput *)output didOutputSampleBuffer:(CMSampleBufferRef)sample
       fromConnection:(AVCaptureConnection *)connection {
    [self receive:sample];
}
- (void)receive:(CMSampleBufferRef)sample {
    auto description = CMSampleBufferGetFormatDescription(sample);
    auto *format = description ? CMAudioFormatDescriptionGetStreamBasicDescription(description) : nullptr;
    auto data = CMSampleBufferGetDataBuffer(sample);
    size_t n = data ? CMBlockBufferGetDataLength(data) : 0;
    if (!format || format->mFormatID != kAudioFormatLinearPCM || format->mSampleRate != 22050 ||
        format->mChannelsPerFrame != 1 || format->mBitsPerChannel != 16 ||
        !(format->mFormatFlags & kAudioFormatFlagIsSignedInteger) ||
        (format->mFormatFlags & kAudioFormatFlagIsBigEndian) || !n || n%2 || n>44100) {
        @synchronized (self) { failed = YES; }
        return;
    }
    std::vector<Byte> bytes(n);
    auto status = CMBlockBufferCopyDataBytes(data,0,n,bytes.data());
    @synchronized (self) {
        if (pending.size()+n/2 > 22050) {
            pending.clear();
            dropped = YES;
        }
        if (status) {
            failed = YES;
            return;
        }
        // Signed little-endian 16-bit PCM to Clover signed 8-bit PCM.
        for (size_t i=1;i<n;i+=2) pending.push_back(bytes[i]);
    }
}
- (BOOL)drain:(std::vector<Byte> &)bytes monitoring:(BOOL)monitoring {
    @synchronized (self) {
        pending.swap(bytes);
        BOOL ok = !failed && (monitoring || !dropped);
        dropped = NO;
        return ok;
    }
}
@end
