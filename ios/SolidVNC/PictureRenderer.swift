// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import Metal
import MetalKit
import SolidVNCMobile

/// Draws the remote picture and its mouse pointer. All functions are for the main thread.
@MainActor
final class PictureRenderer: NSObject, MTKViewDelegate {
    /// The rectangle comes from the number of the vertex, thus the program needs no other data.
    /// The app compiles this text, because a file would need an optional part of Xcode.
    private static let source = """
        #include <metal_stdlib>
        using namespace metal;
        struct Vertex { float4 place [[position]]; float2 position; };
        vertex Vertex placeVertex(uint id [[vertex_id]], constant float4& area [[buffer(0)]]) {
            const float2 position(id & 1, id >> 1);
            return {float4(area.xy + position * area.zw, 0, 1), position};
        }
        fragment half4 colorPixel(Vertex in [[stage_in]], constant bool& opaque [[buffer(0)]],
                                  texture2d<half> picture [[texture(0)]]) {
            // A small negative value keeps small text sharp.
            constexpr sampler linear(filter::linear, mip_filter::linear);
            const half4 pixel = picture.sample(linear, in.position, bias(-0.5));
            const half alpha = opaque ? 1 : pixel.a;
            return half4(pixel.rgb * alpha, alpha);
        }
        """

    /// The connection to show.
    var session: RemoteSession? {
        didSet {
            newPicture = true
            updateCursor()
        }
    }

    private let device: MTLDevice
    private let queue: MTLCommandQueue
    private let pipeline: MTLRenderPipelineState
    private var picture: MTLTexture?
    private var pointer: MTLTexture?
    private var hotspot = CGPoint.zero

    /// Tells to get the full picture, and not only its changes.
    private var newPicture = true

    /// The textures with new pixels. They need new smaller copies.
    private var changed: [MTLTexture] = []

    /// Make a renderer.
    /// - Parameter device: The graphics processor.
    init(device: MTLDevice) throws {
        self.device = device
        queue = device.makeCommandQueue()!
        let library = try device.makeLibrary(source: Self.source, options: nil)
        let description = MTLRenderPipelineDescriptor()
        description.vertexFunction = library.makeFunction(name: "placeVertex")
        description.fragmentFunction = library.makeFunction(name: "colorPixel")
        let target = description.colorAttachments[0]!
        target.pixelFormat = .bgra8Unorm
        target.isBlendingEnabled = true
        target.sourceRGBBlendFactor = .one
        target.sourceAlphaBlendFactor = .one
        target.destinationRGBBlendFactor = .oneMinusSourceAlpha
        target.destinationAlphaBlendFactor = .oneMinusSourceAlpha
        pipeline = try device.makeRenderPipelineState(descriptor: description)
    }

    /// Read the shape of the mouse pointer.
    func updateCursor() {
        pointer = nil
        guard let handle = session?.handle else { return }
        let cursor = sv_viewer_cursor(handle)
        guard cursor.width > 0, let pixels = cursor.pixels else { return }
        hotspot = CGPoint(x: Int(cursor.hotspot_x), y: Int(cursor.hotspot_y))
        pointer = makeTexture(width: Int(cursor.width), height: Int(cursor.height))
        copy(pixels, to: pointer, areas: [sv_rect(x: 0, y: 0, width: cursor.width, height: cursor.height)])
    }

    func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {}

    func draw(in view: MTKView) {
        updatePicture()
        guard let commands = queue.makeCommandBuffer() else { return }
        // The smaller copies keep text legible when the full desktop is on a small screen.
        if !changed.isEmpty, let blit = commands.makeBlitCommandEncoder() {
            changed.forEach(blit.generateMipmaps)
            blit.endEncoding()
            changed = []
        }
        guard let pass = view.currentRenderPassDescriptor, let drawable = view.currentDrawable,
              let encoder = commands.makeRenderCommandEncoder(descriptor: pass) else { return commands.commit() }
        encoder.setRenderPipelineState(pipeline)
        if let session, let picture {
            let layout = session.layout
            let scale = CGFloat(layout.scale)
            let origin = CGPoint(x: CGFloat(layout.x), y: CGFloat(layout.y))
            draw(picture, at: origin, scale: scale, size: view.drawableSize, opaque: true, with: encoder)
            if let pointer {
                // One pixel of the pointer has this minimum size in points.
                let pointerScale = max(scale, 0.8 * view.contentScaleFactor)
                let place = CGPoint(
                    x: origin.x + CGFloat(layout.pointer_x) * scale - hotspot.x * pointerScale,
                    y: origin.y + CGFloat(layout.pointer_y) * scale - hotspot.y * pointerScale)
                draw(pointer, at: place, scale: pointerScale, size: view.drawableSize, opaque: false, with: encoder)
            }
        }
        encoder.endEncoding()
        commands.present(drawable)
        commands.commit()
    }

    /// Draw a texture.
    /// - Parameters:
    ///   - texture: The texture.
    ///   - place: The left side and the top in pixels.
    ///   - scale: The size of one pixel of the texture.
    ///   - size: The size of the view in pixels.
    ///   - opaque: True to ignore the transparency.
    ///   - encoder: Receives the commands.
    private func draw(
        _ texture: MTLTexture, at place: CGPoint, scale: CGFloat, size: CGSize, opaque: Bool,
        with encoder: MTLRenderCommandEncoder
    ) {
        let right = 2 / max(size.width, 1), down = -2 / max(size.height, 1)
        var area = SIMD4<Float>(
            Float(place.x * right - 1), Float(place.y * down + 1),
            Float(CGFloat(texture.width) * scale * right), Float(CGFloat(texture.height) * scale * down))
        var opaque = opaque
        encoder.setVertexBytes(&area, length: MemoryLayout.size(ofValue: area), index: 0)
        encoder.setFragmentBytes(&opaque, length: 1, index: 0)
        encoder.setFragmentTexture(texture, index: 0)
        encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
    }

    /// Copy the changes of the remote picture to the texture.
    private func updatePicture() {
        guard let handle = session?.handle else { return }
        let context = Unmanaged.passUnretained(self).toOpaque()
        sv_viewer_draw(handle, newPicture, { context, pixels, width, height, changes, count in
            let renderer = Unmanaged<PictureRenderer>.fromOpaque(context!).takeUnretainedValue()
            let areas = UnsafeBufferPointer(start: changes, count: count)
            MainActor.assumeIsolated {
                renderer.update(pixels!, width: Int(width), height: Int(height), areas: areas)
            }
        }, context)
    }

    /// Copy the areas that changed.
    private func update(
        _ pixels: UnsafePointer<UInt32>, width: Int, height: Int, areas: UnsafeBufferPointer<sv_rect>
    ) {
        newPicture = false
        if picture?.width == width, picture?.height == height {
            copy(pixels, to: picture, areas: areas)
        } else {
            picture = makeTexture(width: width, height: height)
            copy(pixels, to: picture, areas: [sv_rect(x: 0, y: 0, width: Int32(width), height: Int32(height))])
        }
    }

    /// Make a texture with smaller copies.
    private func makeTexture(width: Int, height: Int) -> MTLTexture? {
        let description = MTLTextureDescriptor.texture2DDescriptor(
            pixelFormat: .bgra8Unorm, width: width, height: height, mipmapped: true)
        return device.makeTexture(descriptor: description)
    }

    /// Copy pixels to a texture of the same size.
    private func copy(
        _ pixels: UnsafePointer<UInt32>, to texture: MTLTexture?, areas: some Sequence<sv_rect>
    ) {
        guard let texture else { return }
        for area in areas {
            let x = Int(area.x), y = Int(area.y)
            texture.replace(
                region: MTLRegionMake2D(x, y, Int(area.width), Int(area.height)), mipmapLevel: 0,
                withBytes: pixels + y * texture.width + x, bytesPerRow: texture.width * 4)
        }
        changed.append(texture)
    }
}
