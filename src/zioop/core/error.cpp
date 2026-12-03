module zioop.core.errors;

namespace core {

    void Error::store(const std::string_view text) noexcept {
        m_length = std::min(text.size(), m_buffer.size() - 1);

        std::copy_n(
            text.begin(),
            m_length,
            m_buffer.begin()
        );

        m_buffer[m_length] = '\0';
    }

}